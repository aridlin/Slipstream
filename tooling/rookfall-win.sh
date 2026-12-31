#!/bin/bash
# Static Windows story edition. Run from the Slipstream source tree.
set -euo pipefail
rook="$(realpath "$1")"
out="$(realpath -m "$2")"
sdk="$PWD/work/win64/prefix"
export TMPDIR="$PWD/work/win64/tmp" XDG_CACHE_HOME="$PWD/work/cache"
mkdir -p "$out" "$TMPDIR" "$XDG_CACHE_HOME"
python3 -B tooling/story.py --generate-only "$rook" "$out"
python3 -B "$rook/tools/embed-notices.py" "$out/third_party_notices.hpp" "$out/release_version.h"
(cd "$rook"; x86_64-w64-mingw32-windres -I"$out" ports/windows/icon.rc -O coff -o "$out/icon.o")
x86_64-w64-mingw32-g++ -std=c++17 -O2 -s "-ffile-prefix-map=$rook=Rookfall" -mwindows -DROOK_EMBED_NOTICES \
    -I"$out" -I"$rook/src" -I"$rook/include" -I"$sdk/include" -I"$sdk/include/SDL2" -I"$sdk/include/opus" \
    "$out/app.cpp" "$out/icon.o" "$out/soundtrack.S" -static -pthread -L"$sdk/lib" \
    -Wl,--stack,8388608,--gc-sections,--no-insert-timestamp -lSDL2 -lopusfile -lopus -logg \
    -lm -ldinput8 -ldxguid -ldxerr8 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lshell32 \
    -lcomdlg32 -lsetupapi -lversion -luuid -lwinhttp -lbcrypt -o "$out/Rookfall.exe"
