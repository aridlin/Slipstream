# Rookfall on Linux x86-64

## Launch

The release file contains Rookfall and Slipstream. The desktop needs glibc 2.29 or newer and OpenGL ES 3 graphics support. SDL2, the audio codecs, font rasterizer, image decoder, compression library and C++ runtime are linked statically. Linux update checks use the system's curl and OpenSSL tools. The Slipstream telemetry option uses libcurl.so.4 dynamically.

```sh
chmod +x Rookfall-Linux-x64
./Rookfall-Linux-x64
```

A normal solo victory opens the crossing. Use `./Rookfall-Linux-x64 --preview-ending` for the preview. The Rookfall profile stays under SDL's usual `aridlin/rookfall` location. Launching Slipstream through Rookfall uses the `Aridlin/Slipstream-story` profile.

## Build the combined executable

Use the Slipstream source tree and keep a clean Rookfall 0.24.0 checkout (commit `bffd8e751c009ba109f23cd603113430f4681332`) for the story generator. The version and credits come from a second checkout of the release being packaged. Use separate absolute paths without spaces. Build on a mounted drive with ample free storage.

1. Prepare an Ubuntu 20.04 amd64 sysroot with the GCC 9 C++ development files, glibc development headers, zlib development files and GLES development package. This is the target filesystem, including `usr/` and `lib/`.
2. Build the original Rookfall Linux SDK in that environment with the 0.24.0 checkout's `ports/linux/build-standalone.sh`. Set `SDL2_SOURCE` to an extracted SDL 2.32.10 source tree, `ROOK_LINUX_BUILD_DIR` to the SDK output directory, and optionally `ROOK_AUDIO_ARCHIVES` to the verified offline audio archives. This produces the `sdl/` and `game/` layouts used below. The binary itself is rebuilt from source.
3. On the build host, install Clang and LLD, GNU Make, CMake, Ninja, GNU binutils, Python 3.12 or newer, FFmpeg with libopus and the GLM and libcurl development headers. The release was tested with Clang 23. Place the libpng 1.6.54, FreeType 2.14.1 and XZ 5.8.2 source archives listed in `tooling/win_deps.py` in one directory. The cross-build checks SHA-256 digests and performs no network downloads.
4. From the Slipstream root, run

```sh
export ROOK_LINUX_SYSROOT=/path/to/focal-amd64
export ROOK_LINUX_BASE=/path/to/standalone-sdk
export ROOK_SITE=/path/to/versioned-rookfall
export ROOK_LINUX_ARCHIVES=/path/to/archives
bash tooling/rookfall-linux.sh /path/to/rookfall-0.24.0 /path/to/build /path/to/release
```

Use a dedicated scratch directory. A fresh directory is appropriate after changing the target sysroot, compiler or source archives. `BUILD_JOBS` controls parallel compilation. `GLM_DIR` and `CURL_INCLUDE` can point at the directories containing `glm.hpp` and `curl.h` respectively.

The helper generates the primary-profile Rookfall sources in scratch, compiles both games with separate entry points and tests the resulting binary. It rejects unexpected dynamic libraries, a newer glibc requirement and files larger than the updater's 32 MiB limit. It runs `--version`, `--verify-menu` and `--verify-handoff` with disabled updates, isolated profile paths, offscreen video and dummy audio. The handoff test needs a working EGL and GLES driver. The file is copied into the release directory only if these checks pass.
