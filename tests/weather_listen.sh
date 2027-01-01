#!/usr/bin/env bash
# bash tests/weather_listen.sh /path/to/slipstream /mounted/secondary/new-folder
# Requires the game's native build dependencies, Git, Python 3 and FFmpeg.
# A/B FLACs play c130a3d, 600 ms silence, 8386ab9. The stock mixes are
# rendered at 48 kHz stereo. No output device, profiles, speech or menus.
set -euo pipefail
umask 077
ulimit -c 0
test "$#" = 2 || { echo "usage: $0 SOURCE_REPO NEW_OUTPUT_FOLDER" >&2; exit 2; }
src=$(realpath "$(dirname "$0")")
repo=$(realpath "$1")
dest=$(realpath -m "$2")
parent=$(dirname "$dest")
# Require a writable, separately mounted scratch volume. Verify the physical
# drive and its free space before launching. Never replace an existing folder.
test -d "$parent" && test -w "$parent" && test ! -e "$dest" &&
    test "$(stat -c %d "$parent")" != "$(stat -c %d /)" &&
    test "$(stat -c %d "$parent")" != "$(stat -c %d "$HOME")" &&
    test "$(df --output=avail -k "$parent" | tail -1)" -gt 2097152 ||
    { echo "Use a new folder on a mounted secondary volume with room." >&2; exit 1; }
mkdir "$dest"
L="$dest"
cd "$L"
mkdir tmp home cache logs raw captures tests
export HOME="$L/home" TMPDIR="$L/tmp" TMP="$L/tmp" TEMP="$L/tmp" XDG_CACHE_HOME="$L/cache"
export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share" XDG_STATE_HOME="$HOME/.local/state"
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 SLIPSTREAM_DISABLE_UPDATES=1
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
cp "$src"/weather_{listen.cpp,listen.sh,match.py} tests/
for id in 8386ab9 c130a3d; do
    mkdir "$id"
    git -C "$repo" rev-parse --verify "$id^{commit}" >> logs/revisions.txt
    git -C "$repo" archive "$id" src/ tests/ Makefile assets/ tooling/pack.py | tar -xf - -C "$id"
    make -C "$id" -j2 work/obj/{packed,music,arrivals,combat,flight}.o > "logs/build-$id.log"
done
for id in 8386ab9 c130a3d; do
    cd "$L/$id"
    cp "$L/tests/weather_listen.cpp" tests/
    flags=''
    if [ "$id" = 8386ab9 ]; then flags=-DCURRENT; fi
    pkgs='sdl2 epoxy freetype2 libpng liblzma opusfile'
    g++ -std=c++20 -O1 -Isrc -Iwork/banks $(pkg-config --cflags $pkgs) $flags \
        tests/weather_listen.cpp work/obj/{flight,combat,arrivals,music,packed}.o \
        -pthread -ldl $(pkg-config --libs $pkgs) -o work/weather_listen
done
cd "$L"
8386ab9/work/weather_listen plan
for id in c130a3d 8386ab9; do
    stdbuf -oL "$id/work/weather_listen" "raw/$id-" > "logs/$id.log"
done
for name in rewind clearing front; do
    for id in c130a3d 8386ab9; do
        for mix in fx score; do
            cmp "raw/c130a3d-$name-fx.txt" "raw/$id-$name-$mix.txt"
        done
    done
done
python3 -B tests/weather_match.py
sha256sum captures/*.flac > logs/checksums.sha256
