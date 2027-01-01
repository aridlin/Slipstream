#!/usr/bin/env bash
# Called from the external Android work tree by build.sh. Keys are private
# inputs. No application or staging directory contains signing material.
set -euo pipefail
if [[ ${UNSIGNED_ONLY:-0} != 1 ]]; then
    : "${APK_KEYSTORE:?}" "${APK_KEY_ALIAS:?}"
fi
edition=$1
here="$ROOT/tooling/android"
tools="$ANDROID_HOME/build-tools/35.0.0"
sdk="$ANDROID_HOME/platforms/android-35/android.jar"
rook="$ROOK_ROOT/ports/android"
sdl="$ANDROID_OUT/downloads/SDL2-2.32.10/android-project/app/src/main/java/org/libsdl/app"
stage="$(mktemp -d "$TMPDIR/apk.XXXXXXXX")"
trap 'rm -rf -- "$stage"' EXIT
mkdir -p "$stage"/{classes,dex,assets}
libs=(libSDL2.so libslipstream.so)
res="$rook/res"
case "$edition" in
    rookfall)
        name=Rookfall-Android
        namespace=rookfall
        manifest="$ROOK_MANIFEST"
        # Add just the native-to-Java bridge method to a generated copy.
        # All original service, updater and file-handling methods stay intact.
        sed '/public final class RookfallActivity extends NativeActivity {/r '"$here/official/startFlight.inc" \
            "$rook/java/RookfallActivity.java" > "$stage/RookfallActivity.java"
        grep -q 'public void startFlight(' "$stage/RookfallActivity.java"
        sed 's/^package pl\.aridlin\.blacksun;/package pl.aridlin.rookfall;/' \
            "$here/FlightActivity.java" > "$stage/FlightActivity.java"
        sources=("$stage"/*.java "$here/official/EntryActivity.java" "$rook/java"/{RookfallUpdate,UpdateFeed}.java)
        ;;
    slipstream)
        name=Slipstream-Android
        namespace=slipstream
        manifest="$here/standalone/AndroidManifest.xml"
        sources=("$here/standalone"/*.java)
        # Reuse the desktop public key. Include no signing inputs in the APK.
        sed -n '/BEGIN PUBLIC KEY/,/END PUBLIC KEY/{s/.*-----BEGIN PUBLIC KEY-----/-----BEGIN PUBLIC KEY-----/;p;}' \
            "$ROOT/src/update_key.hpp" | openssl pkey -pubin -outform DER -out "$stage/assets/SlipstreamUpdate.der"
        res="$stage/res"
        mkdir -p "$res/drawable-nodpi"
        cp "$ROOT/assets/Slipstream.png" "$res/drawable-nodpi/slipstream.png"
        ;;
    local)
        name=Rookfall-Local
        namespace=blacksun
        manifest="$here/AndroidManifest.xml"
        sed -e 's/^package pl\.aridlin\.rookfall;/package pl.aridlin.blacksun;/' \
            -e 's/public final class RookfallActivity/public class RookfallActivity/' \
            -e '/RookfallUpdate.check(this);/d' "$rook/java/RookfallActivity.java" > "$stage/RookfallActivity.java"
        sources=("$stage/RookfallActivity.java" "$here"/*.java)
        ;;
    *) exit 2 ;;
esac
if [[ $edition != slipstream ]]; then
    libs+=(librookfall.so)
    cp "$ROOK_ROOT"/{FONT-LICENSE.txt,public/CREDITS.txt,public/music-*.ogg} "$stage/assets/"
fi
javac --release 8 -encoding UTF-8 -classpath "$sdk" -d "$stage/classes" \
    "$sdl"/*.java "$here/net/RoomTransport.java" "${sources[@]}"
"$tools/d8" --min-api 26 --lib "$sdk" --output "$stage/dex" \
    "$stage/classes"/org/libsdl/app/*.class "$stage/classes"/pl/aridlin/network/*.class "$stage/classes/pl/aridlin/$namespace"/*.class
"$tools/aapt2" compile --dir "$res" -o "$stage/res.zip"
cp "$ROOK_ROOT"/third_party/{SDL2,Opus,libogg,opusfile}-LICENSE.txt "$stage/assets/"
cp "$ROOT"/assets/{*-LICENSE,*.txt} "$stage/assets/"
for source in "$ROOT"/assets/{audio,band}/*.txt; do
    case "$source" in
        */audio/SOURCES.txt) notice=SOUND-SOURCES.txt ;;
        */band/SOURCES.txt) notice=BAND-SOURCES.txt ;;
        *) notice=${source##*/} ;;
    esac
    cp "$source" "$stage/assets/$notice"
done
sed -n '/^## Sound and artwork/,/^## Updates/{ /^## Updates/!p; }' "$ROOT/README.md" |
    sed 's|(assets/audio/SOURCES.txt)|(SOUND-SOURCES.txt)|g; s|(assets/band/SOURCES.txt)|(BAND-SOURCES.txt)|g;
         s|(assets/audio/|(|g; s|(assets/|(|g' > "$stage/assets/SLIPSTREAM-CREDITS.txt"
cp downloads/freetype-*/src/bdf/README "$stage/assets/FreeType-bdf.txt"
cp downloads/freetype-*/src/pcf/README "$stage/assets/FreeType-pcf.txt"
cp downloads/freetype-*/docs/FTL.TXT "$stage/assets/FreeType-LICENSE.txt"
cp downloads/libpng-*/LICENSE "$stage/assets/libpng-LICENSE.txt"
cp downloads/xz-*/COPYING.0BSD "$stage/assets/liblzma-LICENSE.txt"
cp "${GLM_LICENSE:-/usr/share/licenses/glm/copying.txt}" "$stage/assets/glm-LICENSE.txt"
"$tools/aapt2" link -I "$sdk" --manifest "$manifest" \
    -0 ogg -A "$stage/assets" -o "$stage/base.apk" "$stage/res.zip"
(cd "$stage/dex" && zip -q "$stage/base.apk" classes.dex)
# Both manifests request native extraction. Deflate the shared objects to
# keep the universal Rookfall APK inside the updater's 32 MiB envelope.
for abi in arm64-v8a x86_64; do
    pkg="$ANDROID_OUT/package"
    if [[ $abi == x86_64 ]]; then pkg="$ANDROID_OUT/x86_64/package"; fi
    files=()
    for lib in "${libs[@]}"; do files+=("lib/$abi/$lib"); done
    (cd "$pkg" && zip -q -9 "$stage/base.apk" "${files[@]}")
done
"$tools/zipalign" -f -P 16 4 "$stage/base.apk" "$stage/aligned.apk"
check_package() {
    "$tools/zipalign" -c -P 16 4 "$1"
    "$tools/aapt2" dump badging "$1" | grep -E "^(package:|native-code:|launchable-activity:)"
    python3 -B "$here/check.py" "$1" "$edition"
}
if [[ ${UNSIGNED_ONLY:-0} == 1 ]]; then
    check_package "$stage/aligned.apk"
    mv "$stage/aligned.apk" "$ANDROID_OUT/$name-unsigned.apk"
    echo "Unsigned package for offline signing only. Do not distribute or install."
    sha256sum "$ANDROID_OUT/$name-unsigned.apk"
    exit 0
fi
if [[ -n ${APK_PASSWORD_FILE:-} ]]; then
    password="file:$APK_PASSWORD_FILE"
else
    : "${APK_STORE_PASS:?}"
    password=env:APK_STORE_PASS
fi
"$tools/apksigner" sign --ks "$APK_KEYSTORE" --ks-key-alias "$APK_KEY_ALIAS" \
    --ks-pass "$password" --v4-signing-enabled false \
    --out "$stage/release.apk" "$stage/aligned.apk"
"$tools/apksigner" verify --verbose --print-certs "$stage/release.apk" > "$stage/signature.txt"
if [[ $edition == rookfall ]]; then
    # Public certificate fingerprint of the installed 0.24.0 release.
    grep -q 'certificate SHA-256 digest: bb91c86d49236cbd546195c480a85ddd437d6e20f0ae0efaf088ddb39a99eb38' \
        "$stage/signature.txt" || { echo "Rookfall release signer mismatch" >&2; exit 1; }
fi
check_package "$stage/release.apk"
mv "$stage/release.apk" "$ANDROID_OUT/$name.apk"
sha256sum "$ANDROID_OUT/$name.apk"
