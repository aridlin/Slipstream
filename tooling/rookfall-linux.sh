#!/usr/bin/env bash
# Build Rookfall + Slipstream as one Linux x86-64 executable.
# Usage: ROOK_LINUX_SYSROOT=/path/to/focal-root ROOK_SITE=/path/to/release-checkout \
#   bash tooling/rookfall-linux.sh /path/to/rookfall-0.24.0 /path/to/scratch /path/to/output
# Reuse the official standalone SDL/audio SDK at ROOK_LINUX_BASE. All build
# products other than the final executable stay in the supplied scratch folder.
set -euo pipefail
ulimit -c 0
root=$(cd "$(dirname "$0")/.." && pwd -P)
rook=$(realpath "${1:?original Rookfall 0.24 source checkout}")
work=$(realpath -m "${2:?build directory}")
output=$(realpath -m "${3:?output directory}")
sys=$(realpath "${ROOK_LINUX_SYSROOT:?set ROOK_LINUX_SYSROOT to an Ubuntu 20.04 amd64 sysroot}")
base=$(realpath "${ROOK_LINUX_BASE:-$rook/build/linux-focal}")
site=$(realpath "${ROOK_SITE:?set ROOK_SITE to the versioned Rookfall release source}")
archives=$(realpath "${ROOK_LINUX_ARCHIVES:-$root/work/win64/src}")
g="$base/game"
sdk="$work/prefix"
mkdir -p "$work"/{tmp,cache,home,rook,obj,work,logs} "$sdk"/{lib,include} "$output"
export TMPDIR="$work/tmp" HOME="$work/home" XDG_CACHE_HOME="$work/cache" PYTHONDONTWRITEBYTECODE=1
cd "$work"
# The sysroot uses absolute symlinks for these GNU linker names. Resolve
# the sonames inside that root even when linking on a newer host.
for lib in dl.so.2 pthread.so.0 rt.so.1; do
    target="$sys/lib/x86_64-linux-gnu/lib$lib"
    test -f "$target"
    ln -sfn "$target" "$sdk/lib/lib${lib%.*}"
done
ln -sfn "${GLM_DIR:-/usr/include/glm}" "$sdk/include/glm"
ln -sfn "${CURL_INCLUDE:-/usr/include/curl}" "$sdk/include/curl"
test -r "$sdk/include/glm/glm.hpp"
test -r "$sdk/include/curl/curl.h"
test -r "$g/audio/librook_opusfile.a"
test -r "$base/sdl/lib/libSDL2.a"
test -r "$sys/usr/lib/x86_64-linux-gnu/libz.a"
# Static aircraft decoders run before liblzma constructors. Use precomputed CRC tables.
# Do not defer CPU-specific CRC dispatch to a constructor either.
if [[ ! -e "$sdk/precomputed-crc" ]] || ! grep -Fxq 'XZ_CLMUL_CRC:BOOL=OFF' "$work/build-xz/CMakeCache.txt"; then
    # Reuse the pinned source archives shared by the Windows and Android builds.
    python3 -B - "$root/tooling" "$archives" "$work" <<'PY'
from pathlib import Path
import sys, tarfile, hashlib
sys.path.insert(0,sys.argv[1])
from win_deps import archives
for key in ('png','freetype','xz'):
    url,digest=archives[key]
    path=Path(sys.argv[2]) / url.rsplit('/',1)[1]
    if hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
        raise ValueError(f'Unexpected checksum for {path.name}')
    with tarfile.open(path) as archive:
        archive.extractall(Path(sys.argv[3])/'vendor',filter='data')
PY
    build_lib() {
        local name="$1" source="$2"
        shift 2
        {
        cmake -G Ninja -S "$work/vendor/$source" -B "$work/build-$name" \
            -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=MinSizeRel \
            -DCMAKE_C_COMPILER=clang -DCMAKE_C_COMPILER_TARGET=x86_64-linux-gnu \
            -DCMAKE_SYSROOT="$sys" -DCMAKE_INSTALL_PREFIX="$sdk" -DCMAKE_INSTALL_LIBDIR=lib \
            -DCMAKE_C_FLAGS="-ffile-prefix-map=$work=. -ffunction-sections -fdata-sections -fPIC" \
            -DCMAKE_EXE_LINKER_FLAGS="-fuse-ld=lld -L$sdk/lib -static-libgcc" \
            -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
            -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF "$@"
        cmake --build "$work/build-$name" --parallel 4
        cmake --install "$work/build-$name"
        } >"$work/logs/$name.log" 2>&1
    }
    build_lib xz xz-5.8.2 -DXZ_TOOL_XZ=OFF -DXZ_TOOL_XZDEC=OFF -DXZ_TOOL_LZMADEC=OFF \
        -DXZ_TOOL_LZMAINFO=OFF -DXZ_DOC=OFF -DXZ_NLS=OFF -DXZ_SMALL=OFF -DXZ_CLMUL_CRC=OFF -DXZ_THREADS=no -DXZ_EXTERNAL_SHA256=OFF &
    xz=$!
    build_lib png libpng-1.6.54 -DPNG_TESTS=OFF -DPNG_SHARED=OFF -DPNG_STATIC=ON -DPNG_TOOLS=OFF \
        -DZLIB_INCLUDE_DIR="$sys/usr/include" -DZLIB_LIBRARY="$sys/usr/lib/x86_64-linux-gnu/libz.a" &
    png=$!
    build_lib freetype freetype-2.14.1 -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON \
        -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON &
    ft=$!
    failed=0
    for pid in "$xz" "$png" "$ft"; do wait "$pid" || failed=1; done
    if ((failed)); then tail -n 25 "$work"/logs/{png,xz,freetype}.log; exit 1; fi
    touch "$sdk/precomputed-crc"
fi
ln -sfn "$root/src" src
ln -sfn "$root/assets" assets
python3 -B "$root/tooling/story.py" --primary --generate-only "$rook" "$work/rook"
python3 -B "$site/tools/embed-notices.py" "$work/rook/third_party_notices.hpp"
export SLIP_ROOT="$root" ROOK_ROOT="$rook" ROOK_SDK="$g" ROOK_SYS="$sys" ROOK_SDL="$base/sdl"
# The ES test target also enables touchscreen-only controls. Select GLES
# for graphics alone, retaining desktop input, mouse capture and bindings.
cat > desktop-gles.hpp <<'GL'
#define SLIP_TEST_ES
#include "opengl.hpp"
#undef SLIP_TEST_ES
GL
cat > build.mk <<'MAKE'
CXX := clang++
common := --target=x86_64-linux-gnu --sysroot=$(ROOK_SYS) -Os -DNDEBUG -ffunction-sections -fdata-sections -pthread -ffile-prefix-map=$(SLIP_ROOT)=slipstream -ffile-prefix-map=$(ROOK_ROOT)=rookfall -ffile-prefix-map=$(CURDIR)=.
audio := $(ROOK_SDK)/_deps
include_audio := -I$(audio)/opusfile_source-src/include -I$(audio)/ogg-src/include -I$(audio)/ogg-build/include -I$(audio)/opus-src/include
inc := $(include_audio) -isystem $(ROOK_SDL)/include -isystem $(ROOK_SDL)/include/SDL2
flags := $(common) -std=c++20 -include desktop-gles.hpp -Iwork/banks -Isrc -isystem prefix/include -isystem prefix/include/freetype2 $(inc)
objects := $(patsubst src/%.cpp,obj/%.o,$(wildcard src/*.cpp))
libs := $(ROOK_SDL)/lib/libSDL2.a $(ROOK_SDK)/audio/librook_opusfile.a $(audio)/opus-build/libopus.a $(audio)/ogg-build/libogg.a prefix/lib/libfreetype.a prefix/lib/libpng16.a prefix/lib/liblzma.a $(ROOK_SYS)/usr/lib/x86_64-linux-gnu/libz.a
Rookfall-Linux-x64: obj/rook.o obj/soundtrack.o $(objects) $(libs)
	$(CXX) $(common) -fuse-ld=lld -static-libstdc++ -static-libgcc -Wl,--gc-sections,-z,relro,-z,now,-z,noexecstack -s -Lprefix/lib $^ -ldl -lGLESv2 -lm -o $@.new
	mv -f $@.new $@
# The two games have unrelated global Vertex and Run types. Keep their
# constructors and C++ template instantiations distinct in this executable.
obj/rook.o: common += -DVertex=RookVertex -DRun=RookRun
obj/rook.o: rook/app.cpp $(wildcard rook/*.hpp)
	$(CXX) $(common) -std=c++17 -DROOK_EMBED_NOTICES -DROOK_BUNDLED -Irook -I$(ROOK_ROOT)/include -I$(ROOK_ROOT)/src $(inc) -c $< -o $@
obj/soundtrack.o: rook/soundtrack.S
	$(CXX) $(common) -c $< -o $@
work/banks/samples.inc: $(SLIP_ROOT)/tooling/pack.py $(wildcard assets/*.bin assets/band/*.pcm assets/audio/*.pcm assets/audio/*.txt assets/band/*.txt)
	python3 -B $< work/banks
obj/%.o: src/%.cpp work/banks/samples.inc $(SLIP_ROOT)/tooling/rookfall-linux.sh
	$(CXX) $(flags) -MMD -MP -c $< -o $@
obj/main.o: flags += -Dmain=slipstream_game_main
obj/main.o: assets/Slipstream.png
obj/suit.o: assets/sova.motion
obj/room.o: assets/aurelia.xz assets/rookfall.png
obj/runner.o: assets/runner.bin
obj/render.o: assets/press.png
obj/ui.o: assets/mono.ttf assets/display.ttf
-include $(objects:.o=.d)
MAKE
make --no-print-directory -sf build.mk -j"${BUILD_JOBS:-8}" -k Rookfall-Linux-x64
bin="$work/Rookfall-Linux-x64"
readelf -d "$bin" > logs/dynamic
grep NEEDED logs/dynamic
if grep NEEDED logs/dynamic | grep -Ev '\[(libdl\.so\.2|libGLESv2\.so\.2|libm\.so\.6|libpthread\.so\.0|libc\.so\.6|ld-linux-x86-64\.so\.2)\]'; then
    echo "Unexpected shared library in Rookfall" >&2
    exit 1
fi
readelf --version-info "$bin" > logs/requirements
highest=$(grep -oE 'GLIBC_[0-9.]+' logs/requirements | sort -Vu | tail -1)
echo "Highest glibc requirement $highest"
[[ "$(printf '%s\n' "$highest" GLIBC_2.29 | sort -V | tail -1)" == GLIBC_2.29 ]]
[[ $(stat -c '%s' "$bin") -le 33554432 ]]
export ROOKFALL_DISABLE_UPDATES=1 XDG_DATA_HOME="$work/home/data" XDG_CONFIG_HOME="$work/home/config"
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
expected=$(sed -n 's/^#define ROOKFALL_VERSION "\([^"]*\)"/\1/p' "$work/rook/third_party_notices.hpp")
test -n "$expected"
actual=$("$bin" --version)
echo "$actual"
test "$actual" = "Rookfall $expected"
"$bin" --verify-menu
"$bin" --verify-handoff
install -m 755 "$bin" "$output/Rookfall-Linux-x64.new"
mv -f "$output/Rookfall-Linux-x64.new" "$output/Rookfall-Linux-x64"
sha256sum "$output/Rookfall-Linux-x64"
