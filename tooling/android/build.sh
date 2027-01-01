#!/usr/bin/env bash
# Required paths: Android SDK 35, NDK r27, Rookfall 0.24.0 and an external
# writable build directory. Use one private signing identity per edition.
set -euo pipefail
: "${ANDROID_HOME:?}" "${ANDROID_NDK_HOME:?}" "${ROOK_ROOT:?}" "${ANDROID_OUT:?}"
export ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
export ANDROID_OUT="$(cd "$ANDROID_OUT" && pwd)"
export ROOK_ROOT="$(cd "$ROOK_ROOT" && pwd)"
[[ -d "$ANDROID_OUT" && -w "$ANDROID_OUT" && -f "$ROOK_ROOT/src/android.hpp" ]]
export TMPDIR="$ANDROID_OUT/tmp" HOME="$ANDROID_OUT/home" XDG_CACHE_HOME="$ANDROID_OUT/cache"
export ANDROID_USER_HOME="$HOME/.android"
mkdir -p "$TMPDIR" "$HOME" "$XDG_CACHE_HOME"
export JAVA_TOOL_OPTIONS="-Duser.home=$HOME -Djava.io.tmpdir=$TMPDIR"
if [[ -n "${JAVA_HOME:-}" ]]; then export PATH="$JAVA_HOME/bin:$PATH"; fi
cd "$ANDROID_OUT"
edition=${1:-rookfall}
case "$edition" in
    rookfall|local) target=all ;;
    slipstream) target=slipstream ;;
    *) echo "Use build.sh rookfall, slipstream or local" >&2; exit 2 ;;
esac
here="$ROOT/tooling/android"
export ROOK_MANIFEST="$here/official/AndroidManifest.xml"
if [[ $edition == rookfall && -f "$ROOK_ROOT/SLIPSTREAM_REVISION" ]]; then
    # Integrated releases own their version. Keep checking every other
    # manifest field against the flight engine's activity and service set.
    ROOK_MANIFEST="$ROOK_ROOT/ports/android/AndroidManifest.xml"
    without_version() {
        sed -E 's/android:versionCode="[0-9]+"/android:versionCode=""/;s/android:versionName="[0-9]+\.[0-9]+\.[0-9]+"/android:versionName=""/' "$1"
    }
    cmp <(without_version "$here/official/AndroidManifest.xml") <(without_version "$ROOK_MANIFEST") ||
        { echo "Rookfall Android manifest mismatch" >&2; exit 1; }
fi
ROOK_VERSION=$(sed -n 's/.*android:versionName="\([^"]*\)".*/\1/p' "$ROOK_MANIFEST")
[[ $ROOK_VERSION =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
export ROOK_VERSION
# Keep the original ARM64 work directory and a parallel x86_64 tree.
for abi in arm64-v8a x86_64; do (
    export ANDROID_ABI="$abi"
    if [[ "$abi" != arm64-v8a ]]; then
        export ANDROID_ARCHIVES="$ANDROID_OUT/downloads"
        export ANDROID_OUT="$ANDROID_OUT/$abi"
        mkdir -p "$ANDROID_OUT"
        cd "$ANDROID_OUT"
    fi
    if [[ ! -e assets ]]; then ln -s "$ROOT/assets" assets; fi
    [[ assets -ef "$ROOT/assets" ]] || { echo "Wrong Android build directory" >&2; exit 1; }
    if [[ ! -f prefix/deps.stamp || "$here/deps.py" -nt prefix/deps.stamp ||
          "$ROOT/tooling/win_deps.py" -nt prefix/deps.stamp ]]; then
        python3 -B "$here/deps.py"
        touch prefix/deps.stamp
    fi
    if [[ $target == all ]]; then
        # A reused work tree can switch between two integrated checkouts.
        if [[ ! -f rook.version || $(cat rook.version) != "$ROOK_ROOT $ROOK_VERSION" ]]; then
            echo "$ROOK_ROOT $ROOK_VERSION" > rook.version
        fi
    fi
    make -j"${BUILD_JOBS:-6}" -f "$here/native.mk" "$target"
); done
if [[ "${NATIVE_ONLY:-0}" != 1 ]]; then bash "$here/package.sh" "$edition"; fi
