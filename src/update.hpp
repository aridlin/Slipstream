#pragma once
// Adapted from Rookfall's signed desktop updater. Slipstream has a separate
// signing key, update channel, version sequence and per-install staging area.
// Nothing in this header runs on the browser, mobile, or Rookfall paths.
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && (defined(_WIN32) || defined(__linux__))
#include "savefile.hpp"
#include "update_key.hpp"
#include <SDL.h>
#include <array>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>
#ifdef _WIN32
#include <bcrypt.h>
#include <winhttp.h>

#else
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
extern char **environ;
#endif

namespace slipUpdate {
namespace fs = std::filesystem;
static constexpr char version[] = "0.95.0";
static constexpr char feed[] = "https://github.com/aridlin/Slipstream/releases/";
static constexpr char manifestName[] = "update-v1.bin";
static constexpr size_t signatureSize = 384;
static constexpr size_t assetLimit = 32 * 1024 * 1024;
#ifdef _WIN32
static constexpr char assetName[] = "Slipstream-Windows-x64.exe";
#else
static constexpr char assetName[] = "Slipstream-Linux-x64";
#endif
struct Release {
    std::string version, revision, hash;
    size_t size = 0;
};
static bool hex(const std::string &value, size_t size) {
    return value.size() == size && value.find_first_not_of("0123456789abcdef") == std::string::npos;
}
static std::array<int, 3> versionNumber(const std::string &value) {
    std::array<int, 3> parts{};
    std::istringstream in(value);
    char dot1 = 0, dot2 = 0, trailing = 0;
    if (value.size() > 14 || value.find_first_not_of("0123456789.") != std::string::npos ||
        !(in >> parts[0] >> dot1 >> parts[1] >> dot2 >> parts[2]) || dot1 != '.' || dot2 != '.' ||
        (in >> trailing))
        return {};
    return parts;
}
static std::string load(const fs::path &path, size_t limit) {
    std::error_code error;
    auto length = fs::file_size(path, error);
    if (error || length > limit)
        return {};
    std::ifstream in(path, std::ios::binary);
    std::string bytes(size_t(length), '\0');
    return in.read(bytes.data(), bytes.size()) ? bytes : std::string{};
}
static bool store(const fs::path &path, const std::string &bytes) {
    return savefile::write(savefile::utf8(path), bytes, false);
}
static std::string encodeHash(const unsigned char *bytes) {
    static constexpr char alphabet[] = "0123456789abcdef";
    std::string result;
    for (int i = 0; i < 32; i++) {
        result.push_back(alphabet[bytes[i] >> 4]);
        result.push_back(alphabet[bytes[i] & 15]);
    }
    return result;
}
#ifdef _WIN32
struct InternetHandle {
    HINTERNET value = nullptr;
    ~InternetHandle() {
        if (value)
            WinHttpCloseHandle(value);
    }
};
static bool fetch(const std::string &url, const fs::path &path, size_t limit) {
    if (url.rfind(feed, 0) != 0)
        return false;
    std::wstring requestPath = L"/aridlin/Slipstream/releases/";
    requestPath.append(url.begin() + sizeof(feed) - 1, url.end());
    InternetHandle session{WinHttpOpen(L"Slipstream", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                       WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.value)
        return false;
    WinHttpSetTimeouts(session.value, 5000, 5000, 8000, 8000);
    InternetHandle connection{WinHttpConnect(session.value, L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!connection.value)
        return false;
    InternetHandle request{WinHttpOpenRequest(connection.value, L"GET", requestPath.c_str(), nullptr,
                                              WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                              WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH)};
    if (!request.value)
        return false;
    DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    if (!WinHttpSetOption(request.value, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof redirects))
        return false;
    if (!WinHttpSendRequest(request.value, L"Cache-Control: no-cache\r\n", -1L, WINHTTP_NO_REQUEST_DATA, 0, 0,
                            0) ||
        !WinHttpReceiveResponse(request.value, nullptr))
        return false;
    DWORD code = 0, size = sizeof code;
    if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX) ||
        code != 200)
        return false;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    char bytes[32768];
    size_t total = 0;
    DWORD received = 0;
    auto until = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    do {
        if (std::chrono::steady_clock::now() > until ||
            !WinHttpReadData(request.value, bytes, sizeof bytes, &received))
            return false;
        total += received;
        if (total > limit || !out.write(bytes, received))
            return false;
    } while (received);
    out.close();
    return bool(out);
}
static bool digest(const std::string &bytes, std::array<unsigned char, 32> &hash) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        return false;
    bool ok = BCryptHash(algorithm, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char *>(bytes.data())),
                         ULONG(bytes.size()), hash.data(), hash.size()) >= 0;
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return ok;
}
static bool verify(const std::string &content, const std::string &signature, const fs::path &) {
    std::array<unsigned char, 32> hash{};
    if (signature.size() != signatureSize || !digest(content, hash))
        return false;
    static_assert(sizeof(updateModulus) == signatureSize * 2 + 1);
    constexpr BCRYPT_RSAKEY_BLOB header{BCRYPT_RSAPUBLIC_MAGIC, 3072, 3, signatureSize, 0, 0};
    std::array<unsigned char, sizeof(header) + 3 + signatureSize> blob{};
    std::memcpy(blob.data(), &header, sizeof header);
    blob[sizeof header] = 1;
    blob[sizeof header + 2] = 1;
    auto nibble = [](char c) { return c >= 'A' ? c - 'A' + 10 : c - '0'; };
    for (size_t i = 0; i < signatureSize; i++)
        blob[sizeof header + 3 + i] = (nibble(updateModulus[2 * i]) << 4) | nibble(updateModulus[2 * i + 1]);
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_KEY_HANDLE key = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_RSA_ALGORITHM, nullptr, 0) < 0)
        return false;
    BCRYPT_PKCS1_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM};
    bool ok = BCryptImportKeyPair(algorithm, nullptr, BCRYPT_RSAPUBLIC_BLOB, &key, blob.data(), blob.size(),
                                  0) >= 0 &&
              BCryptVerifySignature(key, &padding, hash.data(), hash.size(),
                                    reinterpret_cast<PUCHAR>(const_cast<char *>(signature.data())),
                                    ULONG(signature.size()), BCRYPT_PAD_PKCS1) >= 0;
    if (key)
        BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return ok;
}
static std::string fileHash(const fs::path &path, const fs::path &) {
    std::array<unsigned char, 32> hash{};
    auto bytes = load(path, assetLimit);
    return !bytes.empty() && digest(bytes, hash) ? encodeHash(hash.data()) : "";
}
static fs::path resolved(const fs::path &path) {
    HANDLE file = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return {};
    std::wstring name(32768, L'\0');
    DWORD n = GetFinalPathNameByHandleW(file, name.data(), DWORD(name.size()),
                                        FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    CloseHandle(file);
    if (!n || n >= name.size())
        return {};
    name.resize(n);
    // Only replace files on local volumes. Reject UNC and non-drive names.
    if (name.size() < 7 || name.compare(0, 4, L"\\\\?\\") != 0 || name[5] != L':')
        return {};
    return name.substr(4);
}
static fs::path executable() {
    std::wstring path(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (!n || n >= path.size())
        return {};
    path.resize(n);
    return resolved(path);
}
static bool start(const fs::path &path, const wchar_t *mode, DWORD parent) {
    std::wstring command = L"\"" + path.wstring() + L"\" " + mode + L" " + std::to_wstring(parent);
    STARTUPINFOW init{};
    init.cb = sizeof init;
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(path.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                        path.parent_path().c_str(), &init, &process))
        return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}
#else
static bool run(const std::vector<std::string> &arguments) {
    std::vector<char *> argv;
    for (const auto &arg : arguments)
        argv.push_back(const_cast<char *>(arg.c_str()));
    argv.push_back(nullptr);
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0)
        return false;
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    pid_t pid;
    int launched = posix_spawn(&pid, argv[0], &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (launched != 0)
        return false;
    int status = 0;
    pid_t done;
    do {
        done = waitpid(pid, &status, 0);
    } while (done < 0 && errno == EINTR);
    return done == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
static bool fetch(const std::string &url, const fs::path &path, size_t limit) {
    std::vector<std::string> args = {"/usr/bin/curl",
                                     "-q",
                                     "--fail",
                                     "--silent",
                                     "--proto",
                                     "=https",
                                     "--connect-timeout",
                                     "5",
                                     "--max-time",
                                     limit == 4096 ? "12" : "60",
                                     "--max-filesize",
                                     std::to_string(limit),
                                     "--header",
                                     "Cache-Control: no-cache",
                                     "--output",
                                     path.string()};
    if (url.rfind(feed, 0) != 0)
        return false;
    args.insert(args.end(), {"--location", "--max-redirs", "4", "--proto-redir", "=https"});
    args.push_back(url);
    return run(args);
}
static bool verify(const std::string &content, const std::string &signature, const fs::path &folder) {
    auto key = folder / "key.pem", payload = folder / "payload", sig = folder / "signature";
    return store(key, updatePublicKey) && store(payload, content) && store(sig, signature) &&
           run({"/usr/bin/openssl", "dgst", "-sha256", "-verify", key.string(), "-signature", sig.string(),
                payload.string()});
}
static std::string fileHash(const fs::path &path, const fs::path &folder) {
    auto output = folder / "digest";
    if (!run({"/usr/bin/openssl", "dgst", "-sha256", "-binary", "-out", output.string(), path.string()}))
        return {};
    auto bytes = load(output, 32);
    return bytes.size() == 32 ? encodeHash(reinterpret_cast<const unsigned char *>(bytes.data())) : "";
}
static fs::path executable() {
    std::error_code error;
    return fs::canonical("/proc/self/exe", error);
}
#endif
struct Lock {
#ifdef _WIN32
    HANDLE handle = INVALID_HANDLE_VALUE;
    explicit Lock(const fs::path &path, int attempts = 1) {
        for (int attempt = 0; attempt < attempts; ++attempt) {
            handle = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                                 nullptr);
            if (handle != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION)
                return;
            if (attempt + 1 < attempts)
                Sleep(100);
        }
    }
    explicit operator bool() const { return handle != INVALID_HANDLE_VALUE; }
    ~Lock() {
        if (*this)
            CloseHandle(handle);
    }
#else
    int fd = -1;
    explicit Lock(const fs::path &path) {
        fd = open(path.c_str(), O_NOFOLLOW | O_CREAT | O_RDWR, 0600);
        if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) != 0) {
            close(fd);
            fd = -1;
        }
    }
    explicit operator bool() const { return fd >= 0; }
    ~Lock() {
        if (*this)
            close(fd);
    }
#endif
};
static fs::path directory(const fs::path &target) {
    if (target.empty())
        return {};
    char *data = SDL_GetPrefPath("Aridlin", "Slipstream");
    if (!data)
        return {};
    const auto root = savefile::path(data) / "updates";
    SDL_free(data);
    // Keep independent copies of the game from sharing a download or a lock.
    uint64_t id = 14695981039346656037ull;
    for (unsigned char byte : savefile::utf8(target))
        id = (id ^ byte) * 1099511628211ull;
    return root / std::to_string(id);
}
static void receipt(const fs::path &folder, const std::string &version) {
    savefile::write(savefile::utf8(folder / "notice"), version);
}
static std::string statusNotice(const fs::path &folder) {
    if (folder.empty())
        return {};
    const auto availableVersion = load(folder / "notice", 16);
    const auto available = versionNumber(availableVersion);
    if (available == std::array<int, 3>{})
        return {};
    const auto current = versionNumber(version);
    if (available > current)
        return "UPDATE " + availableVersion + " READY / RESTART";
    if (available == current) {
        std::error_code error;
        fs::remove(folder / "notice", error);
        return "UPDATED TO " + availableVersion;
    }
    return {};
}
static bool privateDirectory(const fs::path &path) {
#ifdef _WIN32
    fs::create_directory(path);
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) &&
           !(attributes & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    if (mkdir(path.c_str(), 0700) != 0 && errno != EEXIST)
        return false;
    struct stat info{};
    return lstat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode) && info.st_uid == geteuid() &&
           !(info.st_mode & 077);
#endif
}
static Release metadata(const fs::path &folder, const std::string &envelope) {
    if (envelope.size() <= signatureSize || envelope.size() > 4096)
        return {};
    auto content = envelope.substr(0, envelope.size() - signatureSize);
    if (!verify(content, envelope.substr(content.size()), folder))
        return {};
    Release release;
    std::istringstream in(content);
    std::string magic;
    if (!(in >> magic >> release.version >> release.revision) || magic != "SLIPSTREAM-UPDATE-1" ||
        versionNumber(release.version) == std::array<int, 3>{} || release.revision.size() != 19 ||
        release.revision.substr(0, 7) != "native-" || !hex(release.revision.substr(7), 12))
        return {};
    // Validate the entire manifest, including the other platform rows.
    for (const char *expected :
         {"Slipstream-Linux-x64", "Slipstream-Windows-x64.exe", "Slipstream-Android.apk"}) {
        std::string name, hash;
        size_t size;
        if (!(in >> name >> size >> hash) || name != expected || !size || size > assetLimit || !hex(hash, 64))
            return {};
        if (name == assetName) {
            release.size = size;
            release.hash = hash;
        }
    }
    if (in >> magic)
        return {};
    return release;
}
static bool matches(const fs::path &path, const fs::path &folder, const Release &release) {
    std::error_code error;
    return release.size && fs::is_regular_file(fs::symlink_status(path, error)) && !error &&
           fs::file_size(path, error) == release.size && !error && fileHash(path, folder) == release.hash;
}
// The only allowed download URLs are derived from our own channel and the
// signed numeric version. Never fetch a URL supplied by a response body.
enum class UpdateResult { Unavailable, Current, Ready };
template <class Fetch>
static UpdateResult download(const fs::path &folder, const fs::path &staged, const std::string &installed,
                             Release &release, Fetch get) {
    const auto candidate = folder / "candidate.bin";
    std::error_code error;
    fs::remove(staged, error);
    if (error)
        return UpdateResult::Unavailable;
    fs::remove(candidate, error);
    if (error)
        return UpdateResult::Unavailable;
    const bool ok = get(std::string(feed) + "latest/download/" + manifestName, candidate, 4096);
    const auto bytes = ok ? load(candidate, 4096) : std::string{};
    fs::remove(candidate, error);
    release = metadata(folder, bytes);
    if (!release.size)
        return UpdateResult::Unavailable;
    if (versionNumber(release.version) <= versionNumber(installed))
        return UpdateResult::Current;
    const std::string url = std::string(feed) + "download/v" + release.version + "/" + assetName;
    if (get(url, staged, release.size) && matches(staged, folder, release) &&
        store(folder / manifestName, bytes))
        return UpdateResult::Ready;
    fs::remove(staged, error);
    return UpdateResult::Unavailable;
}
// Always prepare a new sibling. The executable stays untouched if the cache
// is on a different volume or the installation directory is read-only.
static bool replaceExecutable(const fs::path &prepared, const fs::path &target, const fs::path &folder,
                              const Release &release) {
#ifdef _WIN32
    auto temp =
        target.parent_path() / (L".slipstream-replace-" + std::to_wstring(GetCurrentProcessId()) + L".tmp");
    if (!CopyFileW(prepared.c_str(), temp.c_str(), TRUE))
        return false;
    if (matches(temp, folder, release)) {
        for (int attempt = 0; attempt < 24; ++attempt) {
            if (resolved(target) != target)
                break;
            if (MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return true;
            const DWORD error = GetLastError();
            if (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED &&
                error != ERROR_LOCK_VIOLATION)
                break;
            Sleep(250);
        }
    }
    DeleteFileW(temp.c_str());
    return false;
#else
    // Never overwrite an executable that was changed or removed while the
    // helper was downloading, including a symlink retargeted to a new build.
    struct stat mode{};
    if (lstat(target.c_str(), &mode) || !S_ISREG(mode.st_mode) || mode.st_uid != geteuid() ||
        !(mode.st_mode & S_IWUSR) || mode.st_mode & (S_ISUID | S_ISGID))
        return false;
    auto pattern = (target.parent_path() / ".slipstream-replace-XXXXXX").string();
    int output = mkstemp(pattern.data());
    if (output < 0)
        return false;
    const auto temp = fs::path(pattern);
    auto bytes = load(prepared, assetLimit);
    bool ok = bytes.size() == release.size;
    size_t offset = 0;
    while (ok && offset < bytes.size()) {
        auto length = write(output, bytes.data() + offset, bytes.size() - offset);
        if (length < 0 && errno == EINTR)
            continue;
        if (length <= 0) {
            ok = false;
            break;
        }
        offset += length;
    }
    if (ok)
        ok = fchmod(output, mode.st_mode & 0777) == 0 && fsync(output) == 0;
    if (close(output) != 0)
        ok = false;
    std::error_code error;
    if (ok && matches(temp, folder, release) && fs::equivalent(target, "/proc/self/exe", error) && !error &&
        ::rename(temp.c_str(), target.c_str()) == 0) {
        int dir = open(target.parent_path().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (dir >= 0) {
            fsync(dir);
            close(dir);
        }
        return true;
    }
    unlink(temp.c_str());
    return false;
#endif
}
template <class Fetch>
static int check(const fs::path &target, [[maybe_unused]] unsigned long parent, Fetch get) {
    if (target.empty())
        return 1;
#ifndef _WIN32
    if (access(target.c_str(), W_OK) || access(target.parent_path().c_str(), W_OK))
        return 1;
#endif
    auto folder = directory(target);
    if (folder.empty() || !privateDirectory(folder.parent_path()) || !privateDirectory(folder))
        return 1;
    Lock lock(folder / "lock");
    if (!lock)
        return 0;
    std::error_code ignored;
#ifdef _WIN32
    auto staged = folder / "payload.exe";
    auto installer = folder / "installer.exe";
    // A pending installer owns its loaded image until the original game exits.
    fs::remove(installer, ignored);
    if (ignored)
        return 0;
#else
    auto staged = folder / "payload-app";
#endif
    Release release;
    const auto result = download(folder, staged, version, release, get);
    if (result == UpdateResult::Current)
        return 0;
    if (result != UpdateResult::Ready)
        return 1;
#ifdef _WIN32
    if (!store(folder / "target", savefile::utf8(target)) ||
        !CopyFileW(target.c_str(), installer.c_str(), TRUE))
        return 1;
    if (!start(installer, L"--slipstream-install", parent))
        return 1;
    receipt(folder, release.version);
    return 0;
#else
    const bool installed = replaceExecutable(staged, target, folder, release);
    if (installed)
        receipt(folder, release.version);
    fs::remove(staged, ignored);
    return installed ? 0 : 1;
#endif
}
#ifdef _WIN32
static bool waitForGame(DWORD parent) {
    HANDLE game = OpenProcess(SYNCHRONIZE, FALSE, parent);
    if (!game)
        return GetLastError() == ERROR_INVALID_PARAMETER;
    const DWORD result = WaitForSingleObject(game, INFINITE);
    CloseHandle(game);
    return result == WAIT_OBJECT_0;
}
// Run a copy of the current application, never the download. Re-check the
// signature, target identity, and payload after the player closes the game.
static int installCached(const fs::path &installer, DWORD parent) {
    if (installer.filename() != L"installer.exe")
        return 1;
    const auto folder = installer.parent_path();
    const auto target = savefile::path(load(folder / "target", 32768 * 4));
    if (!target.is_absolute() || !fs::equivalent(folder, directory(target)) || !waitForGame(parent))
        return 1;
    Lock lock(folder / "lock", 24);
    if (!lock)
        return 1;
    const auto original = fileHash(installer, folder);
    const auto staged = folder / L"payload.exe";
    const auto release = metadata(folder, load(folder / manifestName, 4096));
    const bool installed = !original.empty() && original == fileHash(target, folder) &&
                           versionNumber(release.version) > versionNumber(version) &&
                           matches(staged, folder, release) &&
                           replaceExecutable(staged, target, folder, release);
    if (!installed)
        DeleteFileW((folder / L"notice").c_str());
    DeleteFileW(staged.c_str());
    return installed ? 0 : 1;
}
#endif
// Only invoked for the standalone desktop entry point. The small worker is
// independent of the render loop, so offline startup never waits for GitHub.
static int handle(int argc, char **argv, fs::path &notices) {
    const bool checking = argc == 3 && std::strcmp(argv[1], "--slipstream-update") == 0;
#ifdef _WIN32
    const bool installing = argc == 3 && std::strcmp(argv[1], "--slipstream-install") == 0;
#else
    const bool installing = false;
#endif
    const char *disabled = std::getenv("SLIPSTREAM_DISABLE_UPDATES");
    if (disabled && std::strcmp(disabled, "1") == 0)
        return checking || installing ? 0 : -1;
    try {
        if (checking)
            return check(executable(), std::stoul(argv[2]), fetch);
#ifdef _WIN32
        if (installing)
            return installCached(executable(), std::stoul(argv[2]));
#endif
        if (argc != 1)
            return -1;
        auto path = executable();
        if (path.empty())
            return -1;
        notices = directory(path);
        if (notices.empty())
            return -1;
#ifdef _WIN32
        start(path, L"--slipstream-update", GetCurrentProcessId());
#else
        std::string binary = path.string(), parent = std::to_string(getpid());
        char mode[] = "--slipstream-update";
        char *args[] = {binary.data(), mode, parent.data(), nullptr};
        pid_t helper = fork();
        if (helper == 0) {
            pid_t child;
            _exit(posix_spawn(&child, binary.c_str(), nullptr, nullptr, args, environ) == 0 ? 0 : 1);
        }
        if (helper > 0)
            while (waitpid(helper, nullptr, 0) < 0 && errno == EINTR) {
            }
#endif
        return -1;
    } catch (...) {
        return checking || installing ? 1 : -1;
    }
}

static void refresh(const fs::path &folder, std::string &message) {
    if (folder.empty())
        return;
    try {
        auto notice = statusNotice(folder);
        if (!notice.empty() || message.rfind("UPDATE ", 0) == 0)
            message = std::move(notice);
    } catch (...) { /* A missing or unreadable cache must not interrupt play. */
    }
}
} // namespace slipUpdate
#endif
