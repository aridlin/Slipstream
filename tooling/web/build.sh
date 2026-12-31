#!/usr/bin/env bash
# Usage after sourcing emsdk_env.sh: bash tooling/web/build.sh /path/to/rookfall /absolute/build/path
set -euo pipefail
export ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
export ROOK="$(realpath "$1")"
mkdir -p "$2"
export B="$(realpath "$2")"
cd "$B"
mkdir -p cache tmp home dist work/banks prefix/include obj
export HOME=$B/home TMPDIR=$B/tmp XDG_CACHE_HOME=$B/cache NODE_COMPILE_CACHE=$B/cache/node_compile
export EM_CACHE=$B/emcache PYTHONDONTWRITEBYTECODE=1
if [ ! -e prefix/include/glm ]; then ln -s "$(realpath "${GLM_DIR:-/usr/include/glm}")" prefix/include/glm; fi
if [ ! -e assets ]; then ln -s "$ROOT/assets" assets; fi
export ROOK_AUDIO_ARCHIVES="${WEB_ARCHIVES:-$B/../android/downloads}"
if [ ! -d "$ROOK_AUDIO_ARCHIVES" ]; then unset ROOK_AUDIO_ARCHIVES; fi
export PKG_CONFIG_LIBDIR=$B/prefix/lib/pkgconfig
if [ ! -e prefix/lib/librook_opusfile.a ]; then
    emcmake cmake -S "$ROOK/ports/audio" -B audio -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$B/prefix" -DCMAKE_POLICY_VERSION_MINIMUM=3.5
    cmake --build audio --target rook_opusfile -j5
    cmake --install audio --component rook-audio
fi
if [ ! -e prefix/lib/liblzma.a ]; then
    if [ ! -d xz ]; then
        python3 -B "$ROOT/tooling/web/unpack.py"
    fi
    emcmake cmake -S xz -B codec -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$B/prefix" -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF \
        -DXZ_TOOL_XZ=OFF -DXZ_TOOL_XZDEC=OFF -DXZ_TOOL_LZMADEC=OFF -DXZ_TOOL_LZMAINFO=OFF \
        -DXZ_DOC=OFF -DXZ_NLS=OFF -DXZ_SMALL=OFF -DXZ_EXTERNAL_SHA256=OFF -DXZ_THREADS=no
    cmake --build codec --parallel 5
    cmake --install codec
fi
make -f "$ROOT/tooling/web/web.mk" -j5
