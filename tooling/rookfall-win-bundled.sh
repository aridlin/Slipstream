#!/usr/bin/env bash
# Build the standalone flight and combined Windows editions from one set
# of game objects. The release tree supplies the version and notices.
# Run from the native source tree after provisioning work/win64/prefix.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
rook="$(realpath "$1")"
release="$(realpath "$2")"
out="$(realpath -m "$3")"
work="$(realpath -m "${4:-$out/../build-win}")"
sdk="$root/work/win64/prefix"
test -f "$sdk/lib/libSDL2.a"
mkdir -p "$work"/{rook,work/win64,cache,tmp} "$out"
export TMPDIR="$work/tmp" XDG_CACHE_HOME="$work/cache" PYTHONDONTWRITEBYTECODE=1
cd "$work"
for tree in assets src tooling; do
    if [ ! -e "$tree" ]; then ln -s "$root/$tree" "$tree"; fi
    test "$(realpath "$tree")" = "$root/$tree"
done
if [ ! -e work/win64/prefix ]; then ln -s "$sdk" work/win64/prefix; fi
if [ ! -e work/win64/dependencies.stamp ] || [ tooling/win_deps.py -nt work/win64/dependencies.stamp ]; then
    touch work/win64/dependencies.stamp
fi
python3 -B tooling/story.py --generate-only --primary "$rook" "$work/generated"
python3 -B "$release/tools/embed-notices.py" generated/third_party_notices.hpp generated/release_version.h
# Keep timestamps stable when only the flight sources have changed.
for file in generated/*; do
    dest="rook/${file##*/}"
    if ! cmp -s "$file" "$dest"; then cp "$file" "$dest"; fi
done
(cd "$release"; x86_64-w64-mingw32-windres -I"$work/rook" ports/windows/icon.rc -O coff -o "$work/rook/icon.o")
export ROOK="$rook" SDK="$sdk"
make -f tooling/windows.mk -f - -j"${JOBS:-6}" outputs/Slipstream.exe outputs/Rookfall-Windows-x64.exe <<'MAKE'
CXXFLAGS += -pipe
rook/app.o: rook/app.cpp $(wildcard rook/*.hpp rook/*.h $(ROOK)/src/*.hpp $(ROOK)/include/*.hpp)
	$(CXX) -pipe -std=c++17 -O2 -ffunction-sections -fdata-sections -DROOK_EMBED_NOTICES -DROOK_BUNDLED -DVertex=RookVertex -DRun=RookRun \
	    "-ffile-prefix-map=$(ROOK)=Rookfall" "-ffile-prefix-map=$(CURDIR)=Story" \
	    -Irook -I"$(ROOK)/src" -I"$(ROOK)/include" -I"$(SDK)/include" \
	    -I"$(SDK)/include/SDL2" -I"$(SDK)/include/opus" -c $< -o $@
rook/soundtrack.o: rook/soundtrack.S $(wildcard $(ROOK)/public/music-*.ogg)
	$(CXX) -c $< -o $@
rook/flight.o: src/main.cpp $(WIN)/obj/main.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -Dmain=slipstream_game_main -c $< -o $@
outputs/Rookfall-Windows-x64.exe: rook/app.o rook/flight.o rook/soundtrack.o rook/icon.o $(filter-out $(WIN)/obj/main.o,$(OBJ))
	@mkdir -p outputs
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -ldinput8 -ldxguid -ldxerr8 -lcomdlg32 -o $@.new
	mv -f $@.new $@
MAKE
for exe in Slipstream.exe Rookfall-Windows-x64.exe; do
    cp "outputs/$exe" "$out/$exe.new"
    mv -f "$out/$exe.new" "$out/$exe"
done
