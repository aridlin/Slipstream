#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#endif
#include "telemetry.hpp"
#include "flight.hpp"
#include "savefile.hpp"
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(SLIPSTREAM_PLAYTEST)
// The Android and web ports run offline. There is no outbox or upload thread.
struct Telemetry::State {};
Telemetry::Telemetry() = default;
Telemetry::~Telemetry() = default;
std::string Telemetry::identity() {
    return {};
}
bool Telemetry::validId(const std::string &) {
    return false;
}
void Telemetry::configure(bool, const std::string &, const std::string &) {}
bool Telemetry::enabled() const {
    return false;
}
void Telemetry::start(const Game &, bool) {}
void Telemetry::step(const Game &) {}
void Telemetry::delivered(const Game &) {}
void Telemetry::shop(float) {}
void Telemetry::purchase() {}
void Telemetry::next(const Game &) {}
void Telemetry::leave() {}
#else
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#ifndef SLIPSTREAM_TELEMETRY_TEST
#include <winhttp.h>
#endif
#else
#include <sys/random.h>
#endif
#ifdef SLIPSTREAM_TELEMETRY_TEST
int telemetryTestPost(const std::string &body);
#elif !defined(_WIN32)
#include <curl/curl.h>
#include <dlfcn.h>
#endif

std::string Telemetry::identity() {
    unsigned char bytes[16];
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, bytes, sizeof bytes, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
#else
    if (getrandom(bytes, sizeof bytes, GRND_NONBLOCK) != sizeof bytes)
#endif
        return {};
    std::string id;
    for (unsigned char b : bytes) {
        constexpr char hex[] = "0123456789abcdef";
        id += hex[b >> 4];
        id += hex[b & 15];
    }
    return id;
}
bool Telemetry::validId(const std::string &id) {
    return id.size() == 32 && id.find_first_not_of("0123456789abcdef") == std::string::npos;
}

namespace {
using namespace std::chrono;
constexpr char build[] = "0.95.0";
#ifdef _WIN32
constexpr char platform[] = "windows";
#else
constexpr char platform[] = "linux";
#endif
constexpr size_t capacity = 8;
constexpr int expiry = 7 * 24 * 60 * 60;
long long now() {
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

enum Field {
    Kills,
    Drones,
    Rides,
    Grabs,
    Climbs,
    Dashes,
    Perfects,
    Shots,
    Rockets,
    Deaths,
    Falls,
    Rewinds,
    Purchases,
    Contracts,
    Gun,
    Upgrades,
    Scrap,
    Reached,
    Resumed,
    Difficulty,
    Stage,
    Seq,
    ActiveMs,
    ShopMs,
    Fields
};
constexpr const char *names[] = {"kills",     "drones",     "rides",   "grabs",    "climbs",    "dashes",
                                 "perfects",  "shots",      "rockets", "deaths",   "falls",     "rewinds",
                                 "purchases", "contracts",  "gun",     "upgrades", "scrap",     "reached",
                                 "resumed",   "difficulty", "stage",   "seq",      "active_ms", "shop_ms"};
static_assert(std::size(names) == Fields);
enum Outcome { Passed, Victory, Defeat, Leave, Retry, Suspend };
constexpr const char *outcomes[] = {"stage", "victory", "defeat", "leave", "retry", "suspend"};
struct Packet {
    long long created = 0;
    std::string run, player;
    unsigned outcome = 0;
    std::array<unsigned, Fields> stats{};
    bool fresh() const {
        auto timestamp = now();
        return created >= timestamp - expiry && created <= timestamp;
    }
    std::string json() const {
        std::string body = R"({"schema":1,"game":")";
        body += build;
        body += R"(","platform":")";
        body += platform;
        body += R"(","run":")" + run + "\"";
        if (!player.empty())
            body += ",\"player\":\"" + player + "\"";
        body += std::string(",\"outcome\":\"") + outcomes[outcome] + "\"";
        for (size_t i = 0; i < Fields; ++i)
            body += ",\"" + std::string(names[i]) + "\":" + std::to_string(stats[i]);
        return body + "}";
    }
    void write(std::ostream &out) const {
        out << created << ' ' << build << ' ' << run << ' ' << (player.empty() ? "-" : player) << ' '
            << outcome;
        for (auto v : stats)
            out << ' ' << v;
        out << '\n';
    }
    // Never replay arbitrary JSON from disk. Rebuild only allowlisted fields.
    bool read(const std::string &line, const std::string &expected) {
        std::istringstream in(line);
        std::string version;
        if (!(in >> created >> version >> run >> player >> outcome) || version != build || !fresh() ||
            !Telemetry::validId(run) || outcome >= std::size(outcomes))
            return false;
        if (player == "-")
            player.clear();
        if (player != expected)
            return false;
        for (int i = 0; i < Fields; ++i) {
            long long value;
            if (!(in >> value) || value < 0 ||
                value > (i == Upgrades   ? 2147483647LL
                         : i >= ActiveMs ? 4294967295LL
                                         : 10000000LL))
                return false;
            stats[i] = unsigned(value);
        }
        std::string extra;
        return !(in >> extra) && stats[Contracts] <= 7 && stats[Gun] <= 3 && stats[Resumed] <= 1 &&
               stats[Difficulty] <= 2 && stats[Stage] >= 1 && stats[Stage] <= stages;
    }
};

#ifdef SLIPSTREAM_TELEMETRY_TEST
struct Sender {
    int send(const std::string &body, const std::atomic_uint &, unsigned) { return telemetryTestPost(body); }
};
#elif defined(_WIN32)
// A request can still own the body after the outbox is cancelled. WinHTTP
// releases it with its final HANDLE_CLOSING callback. No callback ever
// references the game or the user's consent settings.
class Sender {
    using Handle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
    struct Transfer {
        std::string body;
        std::atomic<DWORD> completed{0};
        explicit Transfer(const std::string &data) : body(data) {}
        static void CALLBACK notify(HINTERNET, DWORD_PTR context, DWORD event, void *info, DWORD size) {
            auto *t = reinterpret_cast<Transfer *>(context);
            if (!t)
                return;
            if (event == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
                delete t;
                return;
            }
            if (event == WINHTTP_CALLBACK_STATUS_HANDLE_CREATED)
                return;
            if (event == WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE &&
                (size != sizeof(DWORD) || !info || *static_cast<DWORD *>(info) != t->body.size()))
                event = WINHTTP_CALLBACK_STATUS_REQUEST_ERROR;
            t->completed.store(event);
        }
    };

  public:
    int send(const std::string &body, const std::atomic_uint &generation, unsigned expected) const {
        if (body.size() > 32768 || generation.load() != expected)
            return 0;
        const auto deadline = steady_clock::now() + milliseconds(3300);
        Handle session(WinHttpOpen(L"Slipstream", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                   WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC),
                       WinHttpCloseHandle);
        if (!session || !WinHttpSetTimeouts(session.get(), 1500, 1500, 1500, 1800))
            return 0;
        Handle connection(WinHttpConnect(session.get(), L"aridlin.pl", INTERNET_DEFAULT_HTTPS_PORT, 0),
                          WinHttpCloseHandle);
        if (!connection)
            return 0;
        Handle request(WinHttpOpenRequest(connection.get(), L"POST", L"/slipstream/telemetry/", nullptr,
                                          WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                          WINHTTP_FLAG_SECURE),
                       WinHttpCloseHandle);
        DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_REDIRECTS;
        if (!request ||
            !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof disabled))
            return 0;
        auto transfer = std::make_unique<Transfer>(body);
        DWORD_PTR context = reinterpret_cast<DWORD_PTR>(transfer.get());
        constexpr DWORD flags = WINHTTP_CALLBACK_FLAG_HANDLES | WINHTTP_CALLBACK_FLAG_REQUEST_ERROR |
                                WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE |
                                WINHTTP_CALLBACK_FLAG_WRITE_COMPLETE |
                                WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE;
        if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof context) ||
            WinHttpSetStatusCallback(request.get(), Transfer::notify, flags, 0) ==
                WINHTTP_INVALID_STATUS_CALLBACK)
            return 0;
        // Context ownership passes to WinHTTP only after successful registration.
        auto *t = transfer.release();
        auto wait = [&](DWORD event) {
            while (generation.load() == expected && steady_clock::now() < deadline) {
                if (DWORD result = t->completed.exchange(0))
                    return result == event;
                std::this_thread::sleep_for(milliseconds(10));
            }
            return false;
        };
        // Establish TLS first and recheck consent before writing the payload.
        DWORD n = static_cast<DWORD>(body.size());
        if (generation.load() != expected ||
            !WinHttpSendRequest(request.get(), L"Content-Type: application/json\r\n", DWORD(-1),
                                WINHTTP_NO_REQUEST_DATA, 0, n, context) ||
            !wait(WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE) ||
            !WinHttpWriteData(request.get(), t->body.data(), n, nullptr) ||
            !wait(WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE) ||
            !WinHttpReceiveResponse(request.get(), nullptr) ||
            !wait(WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE))
            return 0;
        DWORD status = 0, size = sizeof status;
        if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX))
            return 0;
        return int(status);
    }
};
#else
// The portable build runs without libcurl too. Resolve the distro's TLS
// implementation only when the player has opted in and a packet is ready.
class Sender {
    void *lib = dlopen("libcurl.so.4", RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
    template <class T> T symbol(const char *name) {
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
    struct Request {
        const std::atomic_uint &generation;
        unsigned expected;
        size_t remaining = 4096;
    };
    static int cancel(void *ptr, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
        auto &r = *static_cast<Request *>(ptr);
        return r.generation.load() != r.expected;
    }
    static size_t discard(char *, size_t n, size_t count, void *ptr) {
        auto &r = *static_cast<Request *>(ptr);
        if (n * count > r.remaining)
            return 0;
        r.remaining -= n * count;
        return n * count;
    }

  public:
    ~Sender() {
        if (ready)
            finish();
        if (lib)
            dlclose(lib);
    }
    int send(const std::string &body, const std::atomic_uint &generation, unsigned expected) const {
        if (!ready || body.size() > 32768 || generation.load() != expected)
            return 0;
        CURL *h = easy();
        if (!h)
            return 0;
        Request req{generation, expected};
        long status = 0;
        auto headers = append(nullptr, "Content-Type: application/json");
        if (headers && !set(h, CURLOPT_URL, "https://aridlin.pl/slipstream/telemetry/") &&
            !set(h, CURLOPT_HTTPHEADER, headers) && !set(h, CURLOPT_POSTFIELDS, body.c_str()) &&
            !set(h, CURLOPT_POSTFIELDSIZE, long(body.size())) && !set(h, CURLOPT_NOSIGNAL, 1L) &&
            !set(h, CURLOPT_CONNECTTIMEOUT_MS, 1500L) && !set(h, CURLOPT_TIMEOUT_MS, 3300L) &&
            !set(h, CURLOPT_WRITEFUNCTION, discard) && !set(h, CURLOPT_WRITEDATA, &req) &&
            !set(h, CURLOPT_XFERINFOFUNCTION, cancel) && !set(h, CURLOPT_XFERINFODATA, &req) &&
            !set(h, CURLOPT_NOPROGRESS, 0L) && !perform(h))
            info(h, CURLINFO_RESPONSE_CODE, &status);
        release(headers);
        cleanup(h);
        return int(status);
    }
};
#endif

// The worker owns disk and HTTPS work. A consent change invalidates both
// the current transfer and its completion, even if its response arrives late.
struct Outbox {
    const std::string path;
    std::deque<Packet> pending;
    std::mutex mutex;
    std::condition_variable wake;
    std::atomic_uint generation{0};
    bool dirty = false, stopping = false;
    std::thread worker;

    Outbox(const std::string &file, const std::string &player) : path(file) {
        // Close before the worker can atomically replace the file on Windows.
        if (std::ifstream saved(savefile::path(path), std::ios::binary | std::ios::ate); saved) {
            dirty = true;
            if (saved.tellg() <= 16384) {
                saved.seekg(0);
                std::string line;
                while (pending.size() < capacity && std::getline(saved, line)) {
                    Packet p;
                    if (p.read(line, player))
                        pending.push_back(p);
                }
            }
        }
        worker = std::thread([this] { loop(); });
    }
    ~Outbox() {
        {
            std::lock_guard lock(mutex);
            stopping = true;
            ++generation;
        }
        wake.notify_one();
        worker.join();
    }
    void push(const Packet &p) {
        std::lock_guard lock(mutex);
        if (pending.size() >= capacity)
            pending.erase(pending.begin() + 1);
        pending.push_back(p);
        // Persist a suspended leg for the next launch. Starting a new HTTPS
        // request at shutdown could stall exit and race with cancellation.
        if (p.outcome == Suspend)
            stopping = true;
        dirty = true;
        wake.notify_one();
    }
    static void erase(const std::string &file) {
        savefile::remove(file);
        savefile::remove(file + ".tmp");
    }
    void clear() {
        std::lock_guard lock(mutex);
        ++generation;
        pending.clear();
        erase(path);
        dirty = false;
        wake.notify_one();
    }
    void save() {
        dirty = false;
        if (pending.empty())
            return erase(path);
        std::ostringstream out;
        for (auto &p : pending)
            p.write(out);
        if (out)
            savefile::write(path, out.str(), false); // Atomic replacement, no forced disk flush.
    }
    void loop() {
        std::unique_ptr<Sender> sender;
        std::unique_lock lock(mutex);
        steady_clock::time_point next{};
        int delay = 5;
        unsigned version = 0;
        for (;;) {
            if (version != generation.load()) {
                version = generation.load();
                next = {};
                delay = 5;
            }
            while (!pending.empty() && !pending.front().fresh()) {
                pending.pop_front();
                dirty = true;
            }
            if (dirty)
                save();
            if (stopping)
                return;
            if (pending.empty()) {
                wake.wait(lock);
                continue;
            }
            if (steady_clock::now() < next) {
                wake.wait_until(lock, next);
                continue;
            }
            auto body = pending.front().json();
            lock.unlock();
            if (!sender)
                sender = std::make_unique<Sender>();
            int status = sender->send(body, generation, version);
            lock.lock();
            if (version != generation.load())
                continue;
            if (status == 204 || (status >= 400 && status < 500 && status != 408 && status != 429)) {
                pending.pop_front();
                dirty = true;
                delay = 5;
                next = {};
            } else {
                next = steady_clock::now() + seconds(delay);
                delay = std::min(delay * 2, 300);
            }
        }
    }
};
} // namespace

struct Telemetry::State {
    Outbox outbox;
    bool enabled = true;
    std::string player;
    Packet leg;
    std::array<int, Perfects + 1> last{};
    double active = 0, shop = 0;
    State(const std::string &path, const std::string &id) : outbox(path, id), player(id) {}
    void sample(const Game &g, bool baseline = false) {
        const auto &r = g.run;
        auto &v = leg.stats;
        std::array<int, Perfects + 1> counters{r.kills,   r.drones, r.rides,   g.grabs,
                                               g.climbed, g.dashes, g.perfects};
        // Checkpoint and rewind restores can roll counters back. Count only
        // new actions on each attempt, including the ones before a rewind.
        if (!baseline)
            for (size_t i = 0; i < counters.size(); ++i)
                v[i] += std::max(0, counters[i] - last[i]);
        last = counters;
        v[Reached] = std::max(v[Reached], unsigned(std::max(0, g.last)));
        v[Contracts] = r.completed;
        v[Gun] = r.gun;
        v[Upgrades] = r.upgrades;
        v[Scrap] = r.scrap;
    }
    void begin(const Game &g, const std::string &run, unsigned sequence, bool resumed) {
        active = shop = 0;
        leg = {};
        leg.run = run;
        leg.player = player;
        leg.stats[Seq] = sequence;
        leg.stats[Stage] = g.run.stage;
        leg.stats[Difficulty] = g.difficulty;
        leg.stats[Resumed] = resumed;
        sample(g, true);
    }
    void end(Outcome outcome) {
        if (leg.run.empty())
            return;
        auto ms = [](double seconds) { return unsigned(std::clamp(seconds * 1000 + .5, 0., 4294967295.)); };
        leg.stats[ActiveMs] = ms(active);
        leg.stats[ShopMs] = ms(shop);
        leg.created = now();
        leg.outcome = outcome;
        if (active > 0 || shop > 0 || leg.stats[Purchases] || leg.stats[Deaths] || outcome == Victory)
            outbox.push(leg);
        leg.run.clear();
    }
};

Telemetry::Telemetry() = default;
Telemetry::~Telemetry() {
    if (enabled())
        state->end(Suspend);
}
bool Telemetry::enabled() const {
    return state && state->enabled;
}

void Telemetry::configure(bool on, const std::string &id, const std::string &path) {
    if (path.empty())
        return;
    if (!id.empty() && !validId(id))
        on = false;
    if (!state) {
        if (!on)
            return Outbox::erase(path);
        try {
            state = std::make_unique<State>(path, id);
        } catch (const std::system_error &) {
            // A missing worker thread must never prevent play.
        }
        return;
    }
    if (state->enabled == on && state->player == id)
        return;
    state->enabled = on;
    state->player = on ? id : "";
    state->leg = {};
    state->outbox.clear();
}

void Telemetry::start(const Game &g, bool resumed) {
    if (!enabled())
        return;
    state->end(Retry);
    state->begin(g, identity(), 0, resumed);
}
void Telemetry::step(const Game &g) {
    if (!state || state->leg.run.empty())
        return;
    auto &v = state->leg.stats;
    if (g.started)
        state->active += timestep;
    state->sample(g);
    if (g.flags & Fire)
        ++v[g.rocketFX > 0 ? Rockets : Shots];
    if ((g.flags & Saved) || (g.dead && g.run.hearts > 0))
        ++v[Falls];
    if (g.dead) {
        ++v[Deaths];
        if (g.run.lives > 0)
            ++v[Rewinds];
        else
            state->end(Defeat);
    }
}
void Telemetry::delivered(const Game &g) {
    if (!state || state->leg.run.empty())
        return;
    state->sample(g);
    if (g.run.stage == stages)
        state->end(Victory);
}
void Telemetry::shop(float seconds) {
    if (state && !state->leg.run.empty() && seconds > 0)
        state->shop += seconds;
}
void Telemetry::purchase() {
    if (state && !state->leg.run.empty())
        ++state->leg.stats[Purchases];
}
void Telemetry::next(const Game &g) {
    if (!state || state->leg.run.empty())
        return;
    auto run = state->leg.run;
    auto sequence = state->leg.stats[Seq] + 1;
    auto resumed = state->leg.stats[Resumed];
    state->end(Passed);
    state->begin(g, run, sequence, resumed);
}
void Telemetry::leave() {
    if (enabled())
        state->end(Leave);
}
#endif
