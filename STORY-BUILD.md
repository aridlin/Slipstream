# Rookfall + Slipstream / The Black Sun Era

Win the final boss fight in a normal solo run. The corridor beyond the crown takes you to Floor 30. The room is outside the usual floor count. Practice, co-op and incident runs skip this sequence. A solo win also unlocks **Slipstream** on the title screen so you can return to your flight campaign directly.

## Play

- **Linux x86-64** — Extract the folder and run `./Rookfall`. Install SDL2, libopusfile, libopus, GLESv2, libepoxy, libpng, FreeType, liblzma and a recent GNU C++ runtime. Slipstream needs OpenGL 3.3 core. Optional reporting uses libcurl.so.4.
- **Windows x64** — Extract the whole ZIP and start **Rookfall.exe**. Use Windows 10 or 11 with OpenGL 3.3 support.
- **Android ARM64** — Install the APK and open **Rookfall + Slipstream** in landscape. Requires Android 8 or later and OpenGL ES 3. Drag on the left to move, swipe on the right to look and hold Jump in the air to glide. Quit Slipstream to return to Rookfall.

Keep both desktop executables together. The crossover has its own game profiles. Launching the included Slipstream executable directly opens the standalone profile. On Android the package is `pl.aridlin.blacksun`.

## Preview the transition

On Linux run `./Preview-ending.sh`. On Windows open **Preview-ending.cmd**. Both shortcuts start Rookfall with `--preview-ending`. Press Enter or tap to advance the conversation, or let it play. Esc cancels the preview while you're still in Rookfall. In Slipstream, Space skips the current scene. You can skip the conversation in the room and the theft separately.

## Console

**Rookfall** — At the title, hold the backtick key, type `papaj`, release the key, then tap it once. Enter `aurelia` to visit Floor 30 without winning a run. On touchscreens place four fingers on the title rook. Lift them and swipe from the rook left, right, up and down in that order. Tap the rook. Four fingers toggle the console after that.

**Slipstream** — Press backtick, or touch with four fingers in the menu or while paused. Enter a command without a slash.

| Command | Result |
| --- | --- |
| `aurelia` | Start at Sova’s desk and continue into the theft |
| `theft` | Start at the Ytterbium locker |
| `flight 30` or `floor 30` | Play Last Light in practice |
| `ending` | Preview the extraction and the final results screen |
| `exit` | Return to the menu and leave practice |
| `help` | List commands in the console |

Flight jumps and the ending preview run in practice. Your campaign, bank and scores stay separate.

## Rebuild from source

The generator uses a local Rookfall 0.24.0 source checkout. It writes the changed translation unit and headers to a separate directory and leaves the original game intact. From the Slipstream source tree run

```sh
make -j4
python3 -B tooling/story.py /path/to/rookfall-0.24.0 work/story
cp outputs/Slipstream work/story/
work/story/Rookfall --verify-menu
work/story/Rookfall --verify-handoff
outputs/Slipstream --verify crossing
```

For Windows, build Slipstream with `make -f tooling/windows.mk -j8`, then run `bash tooling/rookfall-win.sh /path/to/rookfall-0.24.0 work/story-win` and copy `outputs/Slipstream.exe` next to `Rookfall.exe`. Android signing and build instructions are in `tooling/android/README.md`.

### Editing Sova’s movement

The game ships with the evaluated movement, so Blender is optional. To create a fresh rig use Blender 4.5 from the source root. The first command generates the rig and its initial export. After editing the saved action use just the second command and rebuild the game.

```sh
blender -b --factory-startup --python-exit-code 1 -P tooling/sova.py
blender -b work/sova/outputs/Sova-Departure.blend --python-exit-code 1 -P tooling/export_sova.py
make -j4
```

Keep frames 1–771 at 60 fps. The mannequin shows contact and timing. The game draws Sova’s suit, helmet and equipment over those controls. Move the control bones in Pose Mode. Their locations are in deck space, including the two shoes. The Attitude control stores body yaw, head yaw and nod. Keep control names intact. Set `SOVA_MOTION` to test an export elsewhere before replacing `assets/sova.motion`.

Aurelia uses the project’s Relia character. To repack the original model and face textures, run `python3 -B tooling/relia.py /path/to/Relia.glb` with NumPy and FFmpeg installed.
