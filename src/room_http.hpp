#pragma once
#include <array>
#include <string>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#ifdef __ANDROID__
#include <SDL.h>
#include <jni.h>
#elif defined(_WIN32) && !defined(SLIPSTREAM_PLAYTEST)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <memory>
#elif defined(__linux__)
#include <curl/curl.h>
#include <dlfcn.h>
#endif
#endif

#include "lan.hpp"
#if defined(SLIPSTREAM_PLAYTEST)
#define SLIPSTREAM_ROOM_URL playtest::relay().c_str()
#elif !defined(SLIPSTREAM_ROOM_URL)
#define SLIPSTREAM_ROOM_URL "https://aridlin.pl/slipstream/rooms/"
#endif

// One outstanding exchange per player. The caller owns retry and packet
// ordering. Even an HTTP error gets delivered once (status 0 = no response).
class FlightHTTP {
    static constexpr int limit = 4096;
    bool pending = false;
#ifdef __EMSCRIPTEN__
    // Keep responses in JS until poll. A late promise owns its own record,
    // never a pointer into wasm or a replacement session at the same address.
    void start(const std::string &body) {
        EM_ASM({
            const slots = Module['slipFlightHTTP'] || (Module['slipFlightHTTP'] = new Map());
            const r = ({ controller: new AbortController(), status: -1 });
            slots.set($0, r);
            const bytes = HEAPU8.slice($2, $2 + $3);
            const max = $4;
            const timer = setTimeout(() => r.controller.abort(), 3500);
            fetch(UTF8ToString($1), {
                method: 'POST', credentials: 'omit', cache: 'no-store', redirect: 'error',
                headers: { 'Content-Type': 'text/plain' }, body: bytes,
                signal: r.controller.signal
            }).then(async response => {
                const reader = response.body && response.body.getReader();
                const data = new Uint8Array(max);
                let n = 0;
                while (reader) {
                    const chunk = await reader.read();
                    if (chunk.done) break;
                    if (n + chunk.value.length > max) {
                        r.controller.abort();
                        throw new Error();
                    }
                    data.set(chunk.value, n);
                    n += chunk.value.length;
                }
                r.data = data.subarray(0, n);
                r.status = response.status;
            }).catch(() => { r.status = 0; }).finally(() => clearTimeout(timer));
        }, this, SLIPSTREAM_ROOM_URL, body.data(), int(body.size()), limit);
    }
    bool take(int &status, std::string &out) {
        std::array<char, limit> data;
        int n = EM_ASM_INT({
            const slots = Module['slipFlightHTTP'];
            const r = slots.get($0);
            if (r.status < 0) return -1;
            slots.delete($0);
            HEAP32[$2 >> 2] = r.status;
            if (!r.data) return 0;
            HEAPU8.set(r.data, $1);
            return r.data.length;
        }, this, data.data(), &status);
        if (n < 0) return false;
        out.assign(data.data(), n);
        return true;
    }
    void discard() {
        EM_ASM({
            const slots = Module['slipFlightHTTP'];
            const r = slots.get($0);
            slots.delete($0);
            r.controller.abort();
        }, this);
    }
#else
    // Reuse a single worker and HTTP connection, created only on the first
    // multiplayer action. Never hold the game-facing mutex during network I/O.
    std::mutex guard;
    std::condition_variable wake;
    std::thread worker;
    std::atomic_uint generation{0};
    bool stop = false, queued = false;
    int result = -1;
    std::string packet, reply;

    struct Connection {
#ifdef __ANDROID__
        jclass transport = nullptr;
        jmethodID sendMethod = nullptr;
        static JNIEnv *env() { return static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv()); }
        static bool failed(JNIEnv *e) {
            if (!e->ExceptionCheck()) return false;
            e->ExceptionClear();
            return true;
        }
        // Resolve with the activity's loader on the SDL main thread.
        void prepare() {
            JNIEnv *e = env();
            if (!e) return;
            jclass local = e->FindClass("pl/aridlin/network/RoomTransport");
            if (failed(e) || !local) return;
            transport = static_cast<jclass>(e->NewGlobalRef(local));
            e->DeleteLocalRef(local);
            if (failed(e) || !transport) return;
            sendMethod = e->GetStaticMethodID(transport, "post", "([B)[B");
            if (failed(e)) sendMethod = nullptr;
        }
        ~Connection() {
            if (transport)
                if (auto *e = env()) e->DeleteGlobalRef(transport);
        }
        int send(const std::string &body, std::string &out, const std::atomic_uint &, unsigned) {
            JNIEnv *e = env();
            if (!e || !sendMethod) return 0;
            auto data = e->NewByteArray(jsize(body.size()));
            if (failed(e) || !data) return 0;
            e->SetByteArrayRegion(data, 0, jsize(body.size()), reinterpret_cast<const jbyte *>(body.data()));
            auto res = failed(e) ? nullptr :
                static_cast<jbyteArray>(e->CallStaticObjectMethod(transport, sendMethod, data));
            e->DeleteLocalRef(data);
            if (failed(e) || !res) return 0;
            const int size = e->GetArrayLength(res);
            std::array<unsigned char, limit + 2> bytes;
            if (size >= 2 && size <= int(bytes.size()))
                e->GetByteArrayRegion(res, 0, size, reinterpret_cast<jbyte *>(bytes.data()));
            e->DeleteLocalRef(res);
            if (failed(e) || size < 2 || size > int(bytes.size())) return 0;
            out.assign(reinterpret_cast<const char *>(bytes.data() + 2), size - 2);
            return (int(bytes[0]) << 8) | bytes[1];
        }
#elif defined(_WIN32) && !defined(SLIPSTREAM_PLAYTEST)
        using Handle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
        Handle session{nullptr, WinHttpCloseHandle}, server{nullptr, WinHttpCloseHandle};
        int send(const std::string &body, std::string &out, const std::atomic_uint &ticket, unsigned id) {
            if (!session) {
                session.reset(WinHttpOpen(L"Slipstream", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
                if (!session || !WinHttpSetTimeouts(session.get(), 1500, 1500, 1500, 2000)) {
                    session.reset();
                    return 0;
                }
            }
            if (!server)
                server.reset(WinHttpConnect(session.get(), L"aridlin.pl", INTERNET_DEFAULT_HTTPS_PORT, 0));
            if (!server) return 0;
            Handle req(WinHttpOpenRequest(server.get(), L"POST", L"/slipstream/rooms/", nullptr,
                                         WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                         WINHTTP_FLAG_SECURE), WinHttpCloseHandle);
            DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_REDIRECTS;
            DWORD code = 0, size = sizeof code, len = DWORD(body.size());
            if (!req || !WinHttpSetOption(req.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof disabled) ||
                ticket != id || !WinHttpSendRequest(req.get(), L"Content-Type: text/plain\r\n", DWORD(-1),
                                                   const_cast<char *>(body.data()), len, len, 0) ||
                !WinHttpReceiveResponse(req.get(), nullptr) ||
                !WinHttpQueryHeaders(req.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                     WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX))
                return 0;
            char buf[limit];
            DWORD count = 0;
            while (ticket == id && WinHttpReadData(req.get(), buf, sizeof buf, &count)) {
                if (!count) return int(code);
                if (count > limit - out.size()) return 0;
                out.append(buf, count);
            }
            return 0;
        }
#elif defined(__linux__)
        // Keep the portable binary playable offline without a libcurl dependency.
        void *lib = dlopen("libcurl.so.4", RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        template<class T> T symbol(const char *name) {
            return lib ? reinterpret_cast<T>(dlsym(lib, name)) : nullptr;
        }
        decltype(&curl_global_init) init = symbol<decltype(init)>("curl_global_init");
        decltype(&curl_global_cleanup) finish = symbol<decltype(finish)>("curl_global_cleanup");
        decltype(&curl_easy_init) easy = symbol<decltype(easy)>("curl_easy_init");
        decltype(&curl_easy_cleanup) cleanup = symbol<decltype(cleanup)>("curl_easy_cleanup");
        decltype(&curl_easy_setopt) set = symbol<decltype(set)>("curl_easy_setopt");
        decltype(&curl_easy_perform) perform = symbol<decltype(perform)>("curl_easy_perform");
        decltype(&curl_easy_getinfo) info = symbol<decltype(info)>("curl_easy_getinfo");
        decltype(&curl_slist_append) append = symbol<decltype(append)>("curl_slist_append");
        decltype(&curl_slist_free_all) release = symbol<decltype(release)>("curl_slist_free_all");
        bool ready = init && finish && easy && cleanup && set && perform && info && append && release &&
                     init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
        CURL *handle = ready ? easy() : nullptr;
        curl_slist *headers = ready ? append(nullptr, "Content-Type: text/plain") : nullptr;
        ~Connection() {
            if (handle) cleanup(handle);
            if (headers) release(headers);
            if (ready) finish();
            if (lib) dlclose(lib);
        }
        struct Request {
            const std::atomic_uint &ticket;
            unsigned id;
        };
        static int cancelled(void *ptr, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
            auto &req = *static_cast<Request *>(ptr);
            return req.ticket != req.id;
        }
        static size_t collect(char *bytes, size_t n, size_t count, void *ptr) {
            auto &out = *static_cast<std::string *>(ptr);
            if (n * count > limit - out.size()) return 0;
            out.append(bytes, n * count);
            return n * count;
        }
        int send(const std::string &body, std::string &out, const std::atomic_uint &ticket, unsigned id) {
            Request req{ticket, id};
            long status = 0;
            if (handle && headers && !set(handle, CURLOPT_URL, SLIPSTREAM_ROOM_URL) &&
#ifdef SLIPSTREAM_PLAYTEST
                !set(handle, CURLOPT_NOPROXY, "*") &&
#endif
                !set(handle, CURLOPT_HTTPHEADER, headers) && !set(handle, CURLOPT_POSTFIELDS, body.data()) &&
                !set(handle, CURLOPT_POSTFIELDSIZE, long(body.size())) && !set(handle, CURLOPT_NOSIGNAL, 1L) &&
                !set(handle, CURLOPT_CONNECTTIMEOUT_MS, 1500L) && !set(handle, CURLOPT_TIMEOUT_MS, 3500L) &&
                !set(handle, CURLOPT_WRITEFUNCTION, collect) && !set(handle, CURLOPT_WRITEDATA, &out) &&
                !set(handle, CURLOPT_XFERINFOFUNCTION, cancelled) && !set(handle, CURLOPT_XFERINFODATA, &req) &&
                !set(handle, CURLOPT_NOPROGRESS, 0L) && ticket == id && !perform(handle))
                info(handle, CURLINFO_RESPONSE_CODE, &status);
            return int(status);
        }
#else
        int send(const std::string &, std::string &, const std::atomic_uint &, unsigned) { return 0; }
#endif
    };
#ifdef __ANDROID__
    Connection android;
#endif
    void work() {
#ifdef __ANDROID__
        Connection &conn = android;
#else
        Connection conn;
#endif
        std::unique_lock lock(guard);
        for (;;) {
            wake.wait(lock, [&]{ return stop || queued; });
            if (stop) return;
            std::string request;
            request.swap(packet);
            queued = false;
            unsigned id = generation;
            lock.unlock();
            std::string data;
            int code = conn.send(request, data, generation, id);
            lock.lock();
            if (generation == id) {
                if (code) reply.swap(data);
                else reply.clear();
                result = code;
            }
        }
    }
    void start(const std::string &body) {
        if (!worker.joinable()) {
#ifdef __ANDROID__
            android.prepare();
#endif
            worker = std::thread(&FlightHTTP::work, this);
        }
        std::lock_guard lock(guard);
        packet = body;
        queued = true;
        wake.notify_one();
    }
    bool take(int &status, std::string &out) {
        std::lock_guard lock(guard);
        if (result < 0) return false;
        status = result;
        result = -1;
        out = std::move(reply);
        return true;
    }
    void discard() {
        std::lock_guard lock(guard);
        ++generation;
        queued = false;
        result = -1;
        packet.clear();
        reply.clear();
    }
#endif
    bool invalid = false;

  public:
    FlightHTTP() = default;
    FlightHTTP(const FlightHTTP &) = delete;
    FlightHTTP &operator=(const FlightHTTP &) = delete;
    ~FlightHTTP() {
        cancel();
#ifndef __EMSCRIPTEN__
        if (worker.joinable()) {
            {
                std::lock_guard lock(guard);
                stop = true;
            }
            wake.notify_one();
            worker.join();
        }
#endif
    }
    bool busy() const { return pending; }
    void post(const std::string &body) {
        if (pending) return;
        pending = true;
#ifdef SLIPSTREAM_PLAYTEST
        invalid = playtest::relay().empty() || !body.starts_with("S1 ") || body.size() > 8192;
#else
        invalid = body.size() > 8192;
#endif
        if (!invalid) start(body);
    }
    bool poll(int &status, std::string &response) {
        if (!pending) return false;
        if (invalid) {
            status = 0;
            response.clear();
        } else if (!take(status, response)) return false;
        pending = false;
        return true;
    }
    void cancel() {
        if (pending && !invalid) discard();
        pending = false;
    }
};
