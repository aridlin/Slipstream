#include "replay_export.hpp"
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
static const auto &folder() {
    const char *path = std::getenv("SLIPSTREAM_CLIP_DIR");
    assert(path && *path);
    static const std::string dir = path;
    return dir;
}

static void check(bool result, const ReplayExport &e) {
    if (!result) {
        std::cerr << "Export failed: " << e.message << '\n';
        std::exit(1);
    }
}

static void clean() {
    for (const auto &entry : fs::directory_iterator(folder()))
        assert(entry.path().extension() != ".part");
    assert(waitpid(-1, nullptr, WNOHANG) < 0 && errno == ECHILD);
}

static void failures() {
    ReplayExport e;
    assert(!e.open("", 64, 64));
    assert(!e.open("/", 64, 64));
    assert(!e.open("/home", 64, 64));
    assert(!e.open(".", 64, 64));
    assert(!e.open(folder() + "/unavailable", 64, 64));
    assert(!e.open(folder(), 63, 64));
    assert(!e.open(folder(), 64, 64, 0));
    assert(!e.open(folder(), 64, 64, 14401));
    const auto sig = signal(SIGPIPE, SIG_DFL);
    const auto path = std::string(std::getenv("PATH"));
    setenv("PATH", (folder() + "/missing").c_str(), 1);
    assert(!e.open(folder(), 64, 64) && e.message == "FFMPEG NOT FOUND");
    clean();
    // Spawn this test itself as a non-reading child or one that exits early.
    // These are isolated fixtures in a new directory, never in the app PATH.
    char pattern[] = "encoder-XXXXXX";
    const auto mock = fs::absolute(mkdtemp(pattern));
    fs::create_symlink("/proc/self/exe", mock / "ffmpeg");
    setenv("PATH", mock.c_str(), 1);
    std::vector<unsigned char> data(1920 * 1080 * 4);
    for (const char *mode : {"exit", "stall"}) {
        setenv("REPLAY_TEST_CHILD", mode, 1);
        auto start = std::chrono::steady_clock::now();
        check(e.open(folder(), 1920, 1080), e);
        assert(!e.writeFrame(data.data()) && e.path.empty());
        auto elapsed = std::chrono::steady_clock::now() - start;
        assert(elapsed < std::chrono::seconds(7));
        std::cout << "PASS " << mode << " in "
                  << std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() << " ms\n";
        clean();
    }
    fs::remove(mock / "ffmpeg");
    fs::remove(mock);
    setenv("PATH", path.c_str(), 1);
    unsetenv("REPLAY_TEST_CHILD");
    assert(signal(SIGPIPE, sig) == SIG_DFL);
    check(e.open(folder(), 64, 64), e);
    assert(e.writeFrame(data.data()));
    e.cancel();
    assert(e.path.empty() && !e.writeFrame(data.data()));
    clean();
    {
        ReplayExport scoped;
        check(scoped.open(folder(), 64, 64), scoped);
        assert(scoped.writeFrame(data.data()));
    }
    clean();
    check(e.open(folder(), 64, 64), e);
    assert(e.writeFrame(data.data()) && !e.finish(nullptr, 800));
    clean();
    std::cout << "PASS absent encoder, disabled/invalid paths and dimensions, SIGPIPE, cancel, "
                 "RAII, invalid audio, no leftover files or children\n";
}

int main(int argc, char **argv) {
    if (argc > 1 && std::string(argv[1]) == "-hide_banner") {
        if (const char *mode = std::getenv("REPLAY_TEST_CHILD"); mode && std::string(mode) == "stall")
            pause();
        return 3;
    }
    if (argc == 1) {
        failures();
        return 0;
    }
    // A real source supplies bottom-up RGBA on stdin and f32 stereo in argv[4].
    assert(argc == 5 || argc == 6);
    int w = std::atoi(argv[1]), h = std::atoi(argv[2]), n = std::atoi(argv[3]);
    ReplayExport e;
    check(e.open(folder(), w, h), e);
    auto destination = e.path;
    std::vector<unsigned char> rgba(std::size_t(w) * h * 4);
    std::vector<float> audio(std::size_t(n) * 2 * 800);
    std::ifstream mix(argv[4], std::ios::binary);
    assert(mix.read(reinterpret_cast<char *>(audio.data()), audio.size() * sizeof(float)));
    for (int j = 0; j < n; ++j) {
        assert(std::cin.read(reinterpret_cast<char *>(rgba.data()), rgba.size()));
        check(e.writeFrame(rgba.data()), e);
    }
    if (argc == 6) {
        // Even a new clip appearing under the exact final name between open
        // and finish must survive publication. Only delete our own test marker.
        int marker = ::open(destination.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        assert(marker >= 0 && write(marker, "kept", 4) == 4);
        close(marker);
        assert(!e.finish(audio.data(), audio.size() / 2));
        std::string contents;
        std::ifstream(destination) >> contents;
        assert(contents == "kept" && fs::file_size(destination) == 4);
        fs::remove(destination);
        std::cout << "PASS no clobber on late name collision\n";
    } else {
        check(e.finish(audio.data(), audio.size() / 2), e);
        assert(e.path == destination && fs::file_size(destination) > 0);
        std::cout << destination << '\n';
    }
    clean();
}
