# Slipstream VR · Quest 2

This local ARM64 playtest runs on the headset using OpenXR. It has a separate app ID and save directory. There is no PC streaming or SteamVR dependency. The packaged version uses the offline playtest rules.

## Start

Sideload Slipstream-Quest2.apk with SideQuest or run `adb install -r Slipstream-Quest2.apk` on an authorized Quest 2. Open **Slipstream VR** under Unknown Sources. Face forward at startup. Try the flight school first. Both grips together in a menu reset the forward direction.

The menu and story use a stationary screen. Flight renders a separate view for each eye. Look to steer and aim. You can lean to change your viewpoint. The collision body stays on the simulated route. Weapons are head-aimed.

| Touch input | Action |
| --- | --- |
| Left stick | Move or point in menus |
| Right stick left or right | Snap turn 30° in flight, navigate in menus |
| Right stick up or down | Contracts or right gun in flight, navigate in menus |
| A / B | Jump and hold to glide / dive, confirm / back in menus |
| X / Y | Board or use / EMP |
| Left / right trigger | Grab / fire, back / confirm in menus |
| Left / right grip | Dash / rocket |
| Left / right stick click | Time slip / swap |
| Left menu button | Pause |

## Verification

The desktop offscreen tests cover stereo projection, head motion, snap turns, jump, tracking loss, UI, and simulated OpenXR session transitions. The APK passes Android signing and ZIP checks. The real Quest loader, display, controller bindings, frame time, suspend and resume still require a physical headset.

## Build

In the native source tree use tooling/android/quest/build-quest.sh. Supply the Android SDK, NDK and JDK described in tooling/android/README.md. Use absolute paths. ANDROID_DEPS points to a previous Android arm64 build with prefix and downloads. ANDROID_OUT is a separate build directory on a mounted secondary drive. BASE_APK points to the standard Slipstream Android APK for the bundled license notices. OPENXR_AAR points to the [Khronos 1.1.49 Android loader](https://repo.maven.apache.org/maven2/org/khronos/openxr/openxr_loader_for_android/1.1.49/openxr_loader_for_android-1.1.49.aar). The script checks its checksum. Keep the local test identity under ANDROID_OUT/debug private for future sideload updates. The output is in the release directory alongside ANDROID_OUT.

For the desktop OpenGL ES test with OpenXR development headers and loader installed, use `make -f gles.mk work/test-quest` and run `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy work/test-quest` in a clean source copy with a separate work directory.

