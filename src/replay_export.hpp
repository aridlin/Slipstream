#pragma once
#if defined(__linux__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <ctime>
#include <fcntl.h>
#include <initializer_list>
#include <poll.h>
#include <spawn.h>
#include <string>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

// One solo replay per export, no profile paths or implicit destination.
// Keep one stream open at a time: video is compressed as it arrives, then
// remuxed without transcoding while the producer supplies the finished mix.
class ReplayExport {
  public:
    std::string message, path;

    ReplayExport() = default;
    ReplayExport(const ReplayExport &) = delete;
    ReplayExport &operator=(const ReplayExport &) = delete;
    ~ReplayExport() { reset(); }

    // dir is the explicitly configured SLIPSTREAM_CLIP_DIR. Never create it.
    bool open(const std::string &dir, int width, int height, std::size_t maximumFrames = 1800) {
        reset();
        path.clear();
        message.clear();
        if (maximumFrames == 0 || maximumFrames > 8 * 30 * 60)
            return fail("INVALID CLIP LENGTH");
        frameLimit = maximumFrames;
        if (dir.empty())
            return fail("SET SLIPSTREAM_CLIP_DIR");
        if (width <= 0 || height <= 0 || width > 4096 || height > 4096 || (width | height) % 2)
            return fail("INVALID CLIP SIZE");
        if (dir.front() != '/' || dir.find('\0') != std::string::npos)
            return fail("USE AN ABSOLUTE CLIP FOLDER");
        folder = ::open(dir.c_str(), O_DIRECTORY | O_RDONLY | O_CLOEXEC);
        struct stat root{}, home{}, here{};
        if (folder < 0 || fstat(folder, &here) || stat("/", &root) || stat("/home", &home))
            return fail("CHECK THE CLIP FOLDER");
        if (here.st_dev == root.st_dev || here.st_dev == home.st_dev)
            return fail("CHOOSE A SECONDARY DRIVE");
        // Even a full-length burst at the VBV limit fits twice with room
        // for the audio, container overhead and temporary fast-start index.
        struct statvfs space{};
        if (fstatvfs(folder, &space) || (space.f_flag & ST_RDONLY))
            return fail("CHECK THE CLIP DRIVE");
        // At one-eighth speed the same tape yields four minutes of video.
        // Include both muxes at 90 Mbit/s, the VBV buffers and 380 MiB of headroom.
        const auto need = (380ULL << 20) + frameLimit * 375000ULL;
        if (!space.f_frsize || space.f_bavail < (need + space.f_frsize - 1) / space.f_frsize)
            return fail("INSUFFICIENT SPACE");
        unsigned long long nonce;
        std::time_t now = std::time(nullptr);
        std::tm utc{};
        char stamp[24], suffix[24];
        if (getrandom(&nonce, sizeof nonce, 0) != sizeof nonce || !gmtime_r(&now, &utc) ||
            !std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%SZ", &utc))
            return fail("CLIP NAME UNAVAILABLE");
        std::snprintf(suffix, sizeof suffix, "-%016llx", nonce);
        auto base = std::string("Slipstream-") + stamp + suffix;
        name = base + ".mp4";
        path = dir + (dir.back() == '/' ? "" : "/") + name;
        if (!video.create(folder, "." + base + ".video.part") || !output.create(folder, "." + base + ".mp4.part"))
            return fail("CANNOT CREATE CLIP FILES");

        frameBytes = std::size_t(width) * height * 4;
        std::string shape = std::to_string(width) + "x" + std::to_string(height);
        return start(false, {"-f", "rawvideo", "-pixel_format", "rgba", "-video_size", shape.c_str(),
                             "-framerate", "60", "-i", "pipe:0", "-an", "-filter_threads", "1",
                             "-vf", "vflip,scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
                             "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
                             "-c:v", "libx264", "-threads", "4", "-preset", "veryfast", "-crf", "18",
                             "-maxrate", "90M", "-bufsize", "180M", "-pix_fmt", "yuv420p"});
    }

    bool writeFrame(const unsigned char *rgba) {
        if (child < 0)
            return false;
        if (!rgba || frames >= frameLimit)
            return fail("INVALID VIDEO FRAME");
        if (!sendAll(rgba, frameBytes))
            return fail("VIDEO ENCODER STOPPED");
        ++frames;
        return true;
    }

    // Interleaved float stereo at 48 kHz. Count pairs, not individual floats.
    bool finish(const float *stereo, std::size_t pairs) {
        if (child < 0)
            return false;
        if (!frames || !stereo || pairs != frames * 800)
            return fail("CHECK CLIP AUDIO LENGTH");
        if (!drain())
            return fail("VIDEO ENCODING FAILED");
        if (!start(true, {"-f", "mp4", "-i", "/proc/self/fd/4", "-f",
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
                          "f32le",
#else
                          "f32be",
#endif
                          "-ar", "48000", "-ac", "2", "-i", "pipe:0", "-map", "0:v:0", "-map", "1:a:0",
                          "-c:v", "copy", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart"}))
            return false;
        if (!sendAll(stereo, pairs * 2 * sizeof(float)) || !drain())
            return fail("AUDIO ENCODING FAILED");
        struct stat s{};
        if (fstat(output.fd, &s) || !s.st_size || fdatasync(output.fd) || !output.owned(folder))
            return fail("CLIP WRITE FAILED");
        // Never replace an unrelated file, including one created mid-export.
        if (renameat2(folder, output.leaf.c_str(), folder, name.c_str(), RENAME_NOREPLACE) &&
            linkat(folder, output.leaf.c_str(), folder, name.c_str(), 0))
            return fail("CANNOT PUBLISH CLIP");
        reset();
        message = "CLIP SAVED";
        return true;
    }

    void cancel() {
        if (folder >= 0)
            fail("CLIP CANCELLED");
    }

  private:
    struct Part {
        int fd = -1;
        std::string leaf;
        bool create(int dir, const std::string &file) {
            leaf = file;
            fd = openat(dir, leaf.c_str(), O_RDWR | O_CLOEXEC | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
            return fd >= 0;
        }
        bool owned(int dir) const {
            struct stat a{}, b{};
            return fd >= 0 && !fstat(fd, &a) && !fstatat(dir, leaf.c_str(), &b, AT_SYMLINK_NOFOLLOW) &&
                   a.st_dev == b.st_dev && a.st_ino == b.st_ino;
        }
        void discard(int dir) {
            if (owned(dir))
                unlinkat(dir, leaf.c_str(), 0);
            if (fd >= 0)
                ::close(fd);
            fd = -1;
        }
    } video, output;
    int folder = -1, socket = -1;
    pid_t child = -1;
    std::string name;
    std::size_t frames = 0, frameBytes = 0, frameLimit = 0;
    using Clock = std::chrono::steady_clock;

    void closeInput() {
        if (socket >= 0)
            ::close(socket);
        socket = -1;
    }
    void reset() {
        closeInput();
        if (child > 0) {
            // No signal handlers or shell process groups owned by the game.
            pid_t done;
            do {
                done = waitpid(child, nullptr, WNOHANG);
            } while (done < 0 && errno == EINTR);
            if (!done) {
                kill(child, SIGKILL);
                while (waitpid(child, nullptr, 0) < 0 && errno == EINTR) {}
            }
            child = -1;
        }
        video.discard(folder);
        output.discard(folder);
        if (folder >= 0)
            ::close(folder);
        folder = -1;
        frames = frameBytes = 0;
    }
    bool fail(const char *why) {
        reset();
        path.clear();
        message = why;
        return false;
    }

    bool start(bool mux, std::initializer_list<const char *> options) {
        std::vector<const char *> args{"ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "error", "-y"};
        args.insert(args.end(), options);
        // Only our O_EXCL files reach ffmpeg. In particular -y targets the
        // private descriptor, never the chosen destination or any user text.
        args.insert(args.end(), {"-f", "mp4", "/proc/self/fd/3", nullptr});
        int pair[2];
        if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, pair))
            return fail("CLIP STREAM UNAVAILABLE");
        socket = pair[0];
        // Duplicate above stdin/stdout/stderr and the two child file slots so
        // a game started without a console cannot alias one of the mappings.
        int out = fcntl(mux ? output.fd : video.fd, F_DUPFD_CLOEXEC, 5);
        int in = mux ? fcntl(video.fd, F_DUPFD_CLOEXEC, 5) : -1;
        int error = EINVAL;
        posix_spawn_file_actions_t actions;
        if (out >= 0 && (!mux || in >= 0) && !posix_spawn_file_actions_init(&actions)) {
            bool bad = posix_spawn_file_actions_adddup2(&actions, pair[1], 0) ||
                       posix_spawn_file_actions_adddup2(&actions, out, 3) ||
                       (mux && posix_spawn_file_actions_adddup2(&actions, in, 4)) ||
                       posix_spawn_file_actions_addopen(&actions, 1, "/dev/null", O_WRONLY, 0) ||
                       posix_spawn_file_actions_adddup2(&actions, 1, 2);
#if defined(__GLIBC__) && defined(__GNU_LIBRARY__)
#if __GLIBC_PREREQ(2, 34)
            bad = bad || posix_spawn_file_actions_addclosefrom_np(&actions, mux ? 5 : 4);
#endif
#endif
            pid_t pid;
            if (!bad)
                error = posix_spawnp(&pid, "ffmpeg", &actions, nullptr, const_cast<char **>(args.data()), environ);
            if (!error)
                child = pid;
            posix_spawn_file_actions_destroy(&actions);
        }
        ::close(pair[1]);
        if (out >= 0) ::close(out);
        if (in >= 0) ::close(in);
        if (error)
            return fail(error == ENOENT ? "FFMPEG NOT FOUND" : "CANNOT START FFMPEG");
        return true;
    }

    bool sendAll(const void *p, std::size_t n) {
        const auto *bytes = static_cast<const unsigned char *>(p);
        auto deadline = Clock::now() + std::chrono::seconds(5);
        while (n && Clock::now() < deadline) {
            auto sent = send(socket, bytes, n, MSG_NOSIGNAL | MSG_DONTWAIT);
            if (sent > 0) {
                n -= sent;
                bytes += sent;
            } else if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                pollfd fd{socket, POLLOUT, 0};
                if (poll(&fd, 1, 100) < 0 && errno != EINTR)
                    return false;
            } else if (sent == 0 || errno != EINTR)
                return false;
        }
        return !n;
    }

    bool drain() {
        closeInput();
        auto deadline = Clock::now() + std::chrono::seconds(15);
        while (Clock::now() < deadline) {
            int status;
            auto done = waitpid(child, &status, WNOHANG);
            if (done == child) {
                child = -1;
                return WIFEXITED(status) && WEXITSTATUS(status) == 0;
            }
            if (done < 0 && errno != EINTR) {
                child = -1;
                return false;
            }
            poll(nullptr, 0, 10);
        }
        return false;
    }
};
#endif
