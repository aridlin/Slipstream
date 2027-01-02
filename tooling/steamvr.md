# Slipstream for SteamVR

Start SteamVR, face the direction you want to fly, then run Slipstream-VR. Leave the OpenVR library beside the executable. Launch with --desktop to use the same test profile on a monitor.

Use **Flight School → Briefing** (K, then T) to replay Aurelia’s introduction. Choose **Yes, train** for the seven drills. The VR playtest stores progress in the development profile, separate from the public campaign. It uses the offline playtest rules.

## Flying

Look to aim and steer. Headset position moves the viewpoint, while physical movement does not move the character's collision body. Use the left stick or WASD to move. The right stick turns in 30-degree steps. Let it return to centre between turns. Recenter with F10 or squeeze both grips in a menu. Menus, story scenes and replays use a stationary screen. Flight uses a separate projection for each eye. The monitor mirrors a crop of the left eye.

Keyboard and gamepad bindings remain available. A gamepad connected at startup takes priority over motion controllers. The SteamVR controller mapping uses the legacy button layout. Button identities can vary by headset. The headset aims the weapon. Freehand weapon tracking is not included.

| Action | SteamVR controller | Gamepad |
| --- | --- | --- |
| Move or point in menus | Left stick or pad | Left stick |
| Confirm or go back in menus | Right or left trigger | A or B |
| Navigate choices | Right stick | D-pad |
| Jump or hold to glide | Right A or right pad click | A |
| Board or use | Left A or left pad click | X |
| Fire or grab | Right or left trigger | RT or LT |
| Dash or launch RPG | Left or right grip | LB or RB |
| Dive | Right menu button | B |
| EMP | Right stick up | Y |
| Pause | Left menu button or Esc | Start |

If the headset loses tracking, solo flight pauses. Wait for tracking to recover before resuming. Use a keyboard or gamepad if your controller reserves a button for SteamVR. This is a preview. Physical headset tracking, controller layouts and frame timing still need hardware testing.

## Building from source

The build uses the desktop project dependencies, SDL 2.0.14 or newer and Valve's OpenVR SDK v2.5.1. From https://github.com/ValveSoftware/openvr/tree/v2.5.1 copy headers/openvr.h and LICENSE to work/openvr, plus bin/linux64/libopenvr_api.so or bin/win64/openvr_api.dll. Keep Valve's license with every distribution. No SteamVR runtime or SDK files are needed by the standard game build.

- Linux — make -j5 outputs/Slipstream-VR
- Windows cross-build — make -j5 -f tooling/windows.mk PLAYTEST=1 STEAMVR=1
- Linux offscreen check — make -j5 work/test-steamvr, then run SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy LD_LIBRARY_PATH="$PWD/work/openvr" work/test-steamvr

The test supplies synthetic head and eye matrices and virtual button events to the game. It exercises the renderer and simulation without connecting to a compositor.
