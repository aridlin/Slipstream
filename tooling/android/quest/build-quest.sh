#!/usr/bin/env bash
# Use a dedicated arm64 directory and an existing Slipstream Android dependency build.
set -euo pipefail
: "${ANDROID_HOME:?}" "${ANDROID_NDK_HOME:?}" "${ANDROID_OUT:?}" "${ANDROID_DEPS:?}" "${BASE_APK:?}" "${OPENXR_AAR:?}"
export ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
export SDL_SRC="$ANDROID_DEPS/downloads/SDL2-2.32.10"
export TMPDIR="$ANDROID_OUT/tmp" HOME="$ANDROID_OUT/home" XDG_CACHE_HOME="$ANDROID_OUT/cache"
export JAVA_TOOL_OPTIONS="-Duser.home=$HOME -Djava.io.tmpdir=$TMPDIR -XX:ActiveProcessorCount=4"
if [[ -n ${JAVA_HOME:-} ]]; then export PATH="$JAVA_HOME/bin:$PATH"; fi
[[ -d "$ANDROID_OUT" && "$ANDROID_OUT" != "$ANDROID_DEPS" && -e "$SDL_SRC/LICENSE.txt" ]]
cd "$ANDROID_OUT"
mkdir -p "$HOME" "$TMPDIR" "$XDG_CACHE_HOME"
echo "9a731db8a21bfc5c4be47c8862a508a2e4db3d7167062dc65683cedf7563f0cd  $OPENXR_AAR" | sha256sum -c -
unzip -qo "$OPENXR_AAR" 'jni/arm64-v8a/*' 'prefab/modules/headers/include/*' 'META-INF/LICENSE'
if [[ ! -e prefix ]]; then cp -r "$ANDROID_DEPS/prefix" prefix; fi
if [[ ! -e assets ]]; then ln -s "$ROOT/assets" assets; fi
[[ assets -ef "$ROOT/assets" ]]
make -j"${BUILD_JOBS:-5}" -f "$ROOT/tooling/android/Quest.mk" slipstream
bash "$ROOT/tooling/android/quest/package-quest.sh"
