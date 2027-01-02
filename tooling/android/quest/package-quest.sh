#!/usr/bin/env bash
set -euo pipefail
: "${ROOT:?}" "${ANDROID_HOME:?}" "${SDL_SRC:?}" "${BASE_APK:?}" "${ANDROID_OUT:?}"
cd "$ANDROID_OUT"
out="$ANDROID_OUT/../release"
stage=$(mktemp -d "$TMPDIR/quest.XXXXXX")
mkdir -p "$stage"/{classes,dex,res/drawable-nodpi,assets} "$out"
sdk="$ANDROID_HOME/platforms/android-35/android.jar"
tools="$ANDROID_HOME/build-tools/35.0.0"
src="$ROOT/tooling/android/quest"
cp "$ROOT/assets/Slipstream.png" "$stage/res/drawable-nodpi/slipstream.png"
unzip -qo "$BASE_APK" 'assets/*.txt' 'assets/*-LICENSE' -d "$stage"
cp "$ROOT/assets/band/MACH-CUT.txt" "$stage/assets/"
cp "$ROOT/assets/audio/WEAPONS.txt" "$stage/assets/"
cp META-INF/LICENSE "$stage/assets/OpenXR-LICENSE.txt"
sed -i '/The 48 kHz score plays/i Mach Cut is the default Quest flight score. See MACH-CUT.txt. Original score credits follow.' "$stage/assets/SLIPSTREAM-CREDITS.txt"
cp jni/arm64-v8a/libopenxr_loader.so package/lib/arm64-v8a/
javac --release 8 -encoding UTF-8 -classpath "$sdk" -d "$stage/classes" "$SDL_SRC"/android-project/app/src/main/java/org/libsdl/app/*.java "$src"/QuestActivity.java
"$tools/d8" --min-api 29 --lib "$sdk" --output "$stage/dex" "$stage/classes"/org/libsdl/app/*.class "$stage/classes"/pl/aridlin/slipstream/quest/*.class
"$tools/aapt2" compile --dir "$stage/res" -o "$stage/res.zip"
"$tools/aapt2" link -I "$sdk" --manifest "$src/AndroidManifest.xml" -A "$stage/assets" -o "$stage/base.apk" "$stage/res.zip"
(cd "$stage/dex" && zip -q "$stage/base.apk" classes.dex)
(cd package && zip -q -9 "$stage/base.apk" lib/arm64-v8a/lib{SDL2,slipstream,openxr_loader}.so)
"$tools/zipalign" -P 16 -f 4 "$stage/base.apk" "$stage/aligned.apk"
# Local sideload identity only. Never use a public release key here.
umask 077
mkdir -p "$ANDROID_OUT/debug"
key="$ANDROID_OUT/debug/quest-test.p12"
if [[ ! -e "$key" ]]; then
    openssl rand -hex 32 >"$key.pass"
    keytool -genkeypair -keystore "$key" -storetype PKCS12 -storepass:file "$key.pass" -alias localquest -keyalg RSA -keysize 3072 -dname 'CN=Slipstream Quest local preview' -validity 3650
fi
apk="$out/Slipstream-Quest2.apk"
"$tools/apksigner" sign --ks "$key" --ks-pass file:"$key.pass" --v2-signing-enabled true --v3-signing-enabled false --v4-signing-enabled false --out "$apk" "$stage/aligned.apk"
"$tools/apksigner" verify -v "$apk"
"$tools/zipalign" -c -P 16 4 "$apk"
"$tools/aapt2" dump badging "$apk" | grep -E '^package|native-code|launchable-activity|headtracking|application-label'
unzip -tq "$apk"
sha256sum "$apk"
