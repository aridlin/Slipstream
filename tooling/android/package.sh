#!/usr/bin/env bash
# Called in the external Android work tree by build.sh. The signing key and
# password file are private inputs, never generated or copied into the game.
set -euo pipefail
: "${APK_KEYSTORE:?}" "${APK_PASSWORD_FILE:?}" "${APK_KEY_ALIAS:=blacksun}"
here="$ROOT/tooling/android"
tools="$ANDROID_HOME/build-tools/35.0.0"
sdk="$ANDROID_HOME/platforms/android-35/android.jar"
rook="$ROOK_ROOT/ports/android"
sdl="$ANDROID_OUT/downloads/SDL2-2.32.10/android-project/app/src/main/java/org/libsdl/app"
stage="$(mktemp -d "$TMPDIR/apk.XXXXXXXX")"
trap 'rm -rf -- "$stage"' EXIT
mkdir -p "$stage"/{classes,dex,assets}
# Preserve the original native photo and import services. This separate
# package must never check for or install official Rookfall replacements.
sed -e 's/^package pl\.aridlin\.rookfall;/package pl.aridlin.blacksun;/' \
    -e 's/public final class RookfallActivity/public class RookfallActivity/' \
    -e '/RookfallUpdate.check(this);/d' "$rook/java/RookfallActivity.java" > "$stage/RookfallActivity.java"
javac --release 8 -encoding UTF-8 -classpath "$sdk" -d "$stage/classes" \
    "$sdl"/*.java "$stage/RookfallActivity.java" "$here"/*.java
"$tools/d8" --min-api 26 --lib "$sdk" --output "$stage/dex" \
    "$stage/classes"/{org/libsdl/app,pl/aridlin/blacksun}/*.class
"$tools/aapt2" compile --dir "$rook/res" -o "$stage/res.zip"
cp "$ROOK_ROOT"/{FONT-LICENSE.txt,public/CREDITS.txt,third_party/*-LICENSE.txt,public/music-*.ogg} \
    "$ROOT"/assets/{*-LICENSE,*.txt} "$stage/assets/"
cp "$ROOT/assets/audio/SOURCES.txt" "$stage/assets/SOUND-SOURCES.txt"
cp "$ROOT/assets/audio/ENEMIES.txt" "$stage/assets/ENEMIES.txt"
cp "$ROOT/assets/band/SOURCES.txt" "$stage/assets/BAND-SOURCES.txt"
sed -n '/^## Sound and artwork/,/^## Separate Rookfall edition/{/^## Separate Rookfall edition/!p;}' \
    "$ROOT/README.md" > "$stage/assets/SLIPSTREAM-CREDITS.txt"
cp downloads/freetype-*/src/bdf/README "$stage/assets/FreeType-bdf.txt"
cp downloads/freetype-*/src/pcf/README "$stage/assets/FreeType-pcf.txt"
cp downloads/freetype-*/docs/FTL.TXT "$stage/assets/FreeType-LICENSE.txt"
cp downloads/libpng-*/LICENSE "$stage/assets/libpng-LICENSE.txt"
cp downloads/xz-*/COPYING.0BSD "$stage/assets/liblzma-LICENSE.txt"
cp "${GLM_LICENSE:-/usr/share/licenses/glm/copying.txt}" "$stage/assets/glm-LICENSE.txt"
"$tools/aapt2" link -I "$sdk" --manifest "$here/AndroidManifest.xml" \
    -0 ogg -A "$stage/assets" -o "$stage/base.apk" "$stage/res.zip"
(cd "$stage/dex" && zip -q "$stage/base.apk" classes.dex)
(cd package && zip -q -0 "$stage/base.apk" lib/arm64-v8a/lib{rookfall,SDL2,slipstream}.so)
"$tools/zipalign" -f -P 16 4 "$stage/base.apk" "$stage/aligned.apk"
"$tools/apksigner" sign --ks "$APK_KEYSTORE" --ks-key-alias "$APK_KEY_ALIAS" \
    --ks-pass "file:$APK_PASSWORD_FILE" --v4-signing-enabled false \
    --out "$stage/release.apk" "$stage/aligned.apk"
"$tools/apksigner" verify --verbose "$stage/release.apk"
"$tools/zipalign" -c -P 16 4 "$stage/release.apk"
"$tools/aapt2" dump badging "$stage/release.apk" | grep -E "^(package:|native-code:|launchable-activity:)"
python3 -B "$here/check.py" "$stage/release.apk"
mv "$stage/release.apk" "$ANDROID_OUT/Rookfall-Slipstream.apk"
sha256sum "$ANDROID_OUT/Rookfall-Slipstream.apk"
