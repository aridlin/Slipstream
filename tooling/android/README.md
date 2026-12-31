# Rookfall + Slipstream on Android

The signed ARM64 package uses its own application ID, `pl.aridlin.blacksun`. It keeps
both games' saves separate from their standalone editions. Rookfall's launcher
opens an internal SDL activity for Slipstream. Quitting Slipstream returns to
Rookfall. The standalone update check is omitted.

## Build from Linux

Use Android SDK platform 35, build tools 35.0.0, NDK r27c, JDK 21, CMake,
Ninja, GNU Make, Python 3.12+, FFmpeg with libopus, curl, zip and GLM.
Create a dedicated build directory on a drive with several GiB free.
Keep the signing key outside the source and build trees. Use a private PKCS12
keystore with a key and store password that match, and a password file readable
only by its owner. Supply absolute paths, with no spaces in compiler paths.

```sh
export ANDROID_HOME=/path/to/sdk
export ANDROID_NDK_HOME=/path/to/ndk/27.2.12479018
export JAVA_HOME=/path/to/jdk
export ROOK_ROOT=/path/to/rookfall-0.24.0
export ANDROID_OUT=/path/to/existing/android-build
export APK_KEYSTORE=/private/story.p12
export APK_PASSWORD_FILE=/private/story.pass
export APK_KEY_ALIAS=blacksun
bash tooling/android/build.sh
```

The first build checks existing dependency archives in `work/win64/src` or
`ANDROID_ARCHIVES`, then downloads any missing archives and verifies their
SHA-256 digests. GLM defaults to `/usr/include/glm` with its licence at
`/usr/share/licenses/glm/copying.txt`. Set `GLM_DIR` and `GLM_LICENSE`
for a different installation.

The output is `$ANDROID_OUT/Rookfall-Slipstream.apk`, for Android 8 or later
with OpenGL ES 3. The build verifies the signature, ZIP and ELF alignment,
native entry points, ABI and audio packaging. Retain the same signing key for
updates to this edition.
