#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <atomic>
#else
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

#ifdef __EMSCRIPTEN__
#include "browser_store.hpp"
#endif

namespace savefile {
// SDL paths are UTF-8. Keep that encoding in the app, converting to wide
// strings at the OS boundary instead of using the Windows ANSI code page.
inline std::filesystem::path path(const std::string &name) {
#ifdef _WIN32
    return std::filesystem::path(std::u8string(name.begin(), name.end()));
#else
    return name;
#endif
}
inline std::string utf8(const std::filesystem::path &file) {
#ifdef _WIN32
    auto bytes = file.u8string();
    return {bytes.begin(), bytes.end()};
#else
    return file.native();
#endif
}

inline uint32_t processId() {
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return getpid();
#endif
}

inline bool remove(const std::string &name) {
#ifdef __EMSCRIPTEN__
    if (browserCampaign(name)) return browserCommit(name.c_str(), nullptr, 0, true);
#endif
#ifdef _WIN32
    return DeleteFileW(path(name).c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
#else
    return ::unlink(name.c_str()) == 0 || errno == ENOENT;
#endif
}

// Serialize the checkpoint revision check and commit. Locking the actual
// save file would prevent replacement on Windows and race a rename on Unix.
class ProfileLock {
#ifdef _WIN32
    HANDLE lock = INVALID_HANDLE_VALUE;
#else
    int lock = -1;
#endif
  public:
    ProfileLock(const ProfileLock &) = delete;
    ProfileLock &operator=(const ProfileLock &) = delete;
    explicit ProfileLock(const std::string &name) {
#ifdef __EMSCRIPTEN__
        // Re-read the current revision when another tab advanced this run.
        if (browserRestore(name.c_str())) lock = 0;
#else
        auto dir = path(name).parent_path();
#ifdef _WIN32
        lock = CreateFileW((dir / "bko-v1.lock").c_str(), GENERIC_WRITE | DELETE, 0, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
#else
        lock = ::open(dir.empty() ? "." : dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (lock >= 0 && ::flock(lock, LOCK_EX | LOCK_NB) != 0) {
            ::close(lock);
            lock = -1;
        }
#endif
#endif
    }
    explicit operator bool() const {
#ifdef _WIN32
        return lock != INVALID_HANDLE_VALUE;
#else
        return lock >= 0;
#endif
    }
    ~ProfileLock() {
        if (*this) {
#ifdef _WIN32
            CloseHandle(lock);
#elif !defined(__EMSCRIPTEN__)
            ::close(lock);
#endif
        }
    }
};

// Write the entire snapshot to an exclusive sibling before swapping it in.
// A failed write must never expose a partial transaction or erase the old one.
// Transient queues can skip the disk flush while retaining atomic visibility.
inline bool write(const std::string &name, std::string_view bytes, bool durable = true) {
    if (name.empty())
        return false;
#ifdef __EMSCRIPTEN__
    (void)durable;
    return browserStore(name.c_str(), bytes.data(), bytes.size());
#elif defined(_WIN32)
    const auto target = path(name);
    static std::atomic_uint serial{0};
    std::wstring tmp;
    HANDLE fd = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 16; ++i) {
        tmp = target.native() + L".tmp-" + std::to_wstring(processId()) + L"-" + std::to_wstring(serial++);
        fd = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (fd != INVALID_HANDLE_VALUE)
            break;
        if (GetLastError() != ERROR_FILE_EXISTS)
            return false;
    }
    if (fd == INVALID_HANDLE_VALUE)
        return false;
    while (!bytes.empty()) {
        DWORD n = 0, size = static_cast<DWORD>(bytes.size() > 65536 ? 65536 : bytes.size());
        if (!WriteFile(fd, bytes.data(), size, &n, nullptr) || !n)
            break;
        bytes.remove_prefix(n);
    }
    bool ok = bytes.empty() && (!durable || FlushFileBuffers(fd));
    if (CloseHandle(fd) && ok &&
        MoveFileExW(tmp.c_str(), target.c_str(),
                    MOVEFILE_REPLACE_EXISTING | (durable ? MOVEFILE_WRITE_THROUGH : 0)))
        return true;
    DeleteFileW(tmp.c_str());
#else
    auto tmp = name + ".XXXXXX";
    int fd = ::mkstemp(tmp.data());
    if (fd < 0)
        return false;
    while (!bytes.empty()) {
        auto n = ::write(fd, bytes.data(), bytes.size());
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        bytes.remove_prefix(n);
    }
    bool ok = bytes.empty() && (!durable || ::fsync(fd) == 0);
    if (::close(fd) == 0 && ok && std::rename(tmp.c_str(), name.c_str()) == 0) {
        if (!durable)
            return true;
        auto dir = path(name).parent_path();
        int parent = ::open(dir.empty() ? "." : dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (parent >= 0) {
            ::fsync(parent);
            ::close(parent);
        }
        return true;
    }
    ::unlink(tmp.c_str());
#endif
    return false;
}
} // namespace savefile
