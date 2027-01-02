# Android builds

The ARM64 and x86-64 packages support Android 8 or later and OpenGL ES 3.

| Command from the native project | Output in `$ANDROID_OUT` | Application ID |
| --- | --- | --- |
| `bash tooling/android/build.sh rookfall` | `Rookfall-Android.apk` | `pl.aridlin.rookfall` |
| `bash tooling/android/build.sh slipstream` | `Slipstream-Android.apk` | `pl.aridlin.slipstream` |
| `bash tooling/android/build.sh local` | `Rookfall-Local.apk` | `pl.aridlin.blacksun` |

Rookfall 0.25.8 (123) keeps the original Android save location, online
services and updater. The build checks that the signer matches the public
certificate of release 0.24.0 and enforces the updater's 32 MiB limit.
Rookfall launches Slipstream in a private SDL activity. Leaving the flight
returns to Rookfall.

For integrated Rookfall sources with a `SLIPSTREAM_REVISION` pin, the
package and native version come from Rookfall's own Android manifest.
All other manifest fields must still match the official template. This
lets two Rookfall releases share the flight engine without changing
their Android version codes.

Standalone Slipstream 0.95.5 (22) has its own icon, saves and settings. It
checks GitHub Releases for a signed manifest when launched. Gameplay remains
available offline. A player can download an offered update or defer it.
Before opening Android’s installer, the client verifies the APK size,
SHA-256, application ID, version and signer. Android may ask the player to
allow this installation source. Both prompts can be declined.

For a test build of both games, use `local`. This keeps a separate
application ID and omits the release updater.

## Building on Linux

Install Android SDK platform 35, build tools 35.0.0, NDK r27c, JDK 21,
CMake, Ninja, GNU Make, Python 3.12+, FFmpeg with libopus, OpenSSL, curl, zip and GLM.
Create an external build directory with several GiB free. Use absolute paths
without spaces. All targets use the Rookfall checkout for audio dependencies
and licences. A checkout of the Rookfall 0.25.0 release already has the story
integration. The build detects it and compiles that source directly. For 0.24.0,
it generates the story code in the Android build directory.

```sh
export ANDROID_HOME=/path/to/sdk
export ANDROID_NDK_HOME=/path/to/ndk/27.2.12479018
export JAVA_HOME=/path/to/jdk
export ROOK_ROOT=/path/to/rookfall-0.24.0
export ANDROID_OUT=/path/to/existing/android-build
export APK_KEYSTORE=/private/slipstream.p12
export APK_PASSWORD_FILE=/private/slipstream.pass
export APK_KEY_ALIAS=slipstream
bash tooling/android/build.sh slipstream
```

Select a separate signing identity for each application ID and retain it
for future updates. Keep keys and password files private, outside source
and distribution directories. Use a matching key and store password.
The signing script accepts a protected file in `APK_PASSWORD_FILE` or
an existing `APK_STORE_PASS` environment variable. Set `NATIVE_ONLY=1`
to compile both ABIs without packaging or signing.

To stage an APK for offline signing, omit the key variables and run
`UNSIGNED_ONLY=1 bash tooling/android/build.sh slipstream`. This checks
both ABIs, activities, assets and alignment before writing
`Slipstream-Android-unsigned.apk`. The file cannot be installed or
published as an update until signed and verified with the existing
release identity. This command leaves any signed APK untouched.

The first build checks `work/win64/src` or `ANDROID_ARCHIVES` for dependency
archives, downloads any missing archives and checks SHA-256 digests.
GLM defaults to `/usr/include/glm` with its licence in
`/usr/share/licenses/glm/copying.txt`. Set `GLM_DIR` and `GLM_LICENSE` for
a different installation. Packaging verifies the APK signature, ZIP and ELF
alignment, native entry points, libraries and audio assets.

## Offline update test

From the native project, compile the manifest reader directly on the JVM.
The test generates a temporary signing identity in memory. An optional
second run verifies a finished release against the public key in its APK.

```sh
mkdir -p "$ANDROID_OUT/feed-tests"
javac -d "$ANDROID_OUT/feed-tests" tooling/android/{standalone/UpdateFeed,tests/FeedTest}.java
java -cp "$ANDROID_OUT/feed-tests" pl.aridlin.slipstream.FeedTest
unzip -p "$ANDROID_OUT/Slipstream-Android.apk" assets/SlipstreamUpdate.der > "$ANDROID_OUT/feed-tests/public.der"
java -cp "$ANDROID_OUT/feed-tests" pl.aridlin.slipstream.FeedTest \
  /path/to/update-v1.bin "$ANDROID_OUT/feed-tests/public.der" "$ANDROID_OUT/Slipstream-Android.apk"
```
