# Rookfall + Slipstream / The Black Sun Era

Win the final boss fight in a normal solo run. On Floor 30, walk forward into the tunnel to meet Aurelia, or take the exit to the right for the ordinary ending. You can turn around before reaching the far end. The room is outside the usual floor count. Practice, co-op and incident runs skip this sequence. A solo win also unlocks **Slipstream** on the title screen so you can return to your flight campaign directly.

## Play

Download [Rookfall](https://github.com/aridlin/rookfall/releases) for both games together or [Slipstream](https://github.com/aridlin/Slipstream/releases) to start in flight. Linux and Windows Rookfall each ship as one executable. The combined Android app keeps the existing `pl.aridlin.rookfall` save location. Standalone Slipstream uses its own profile. The web version runs at [aridlin.pl/rookfall](https://aridlin.pl/rookfall/).

## Preview the transition

Pass `--preview-ending` to the Rookfall desktop executable. Move with WASD, arrows, a stick or a drag. During dialogue, Enter, Space or a tap completes the current line. Press again to advance, or let it play. Both games print the dialogue one character at a time. Desktop builds keep the same window and display mode as the camera pulls away from the board. Esc cancels the preview while you're still in Rookfall. In Slipstream, Space skips the current scene. You can skip the conversation in the room and the theft separately. **Main Menu** returns to the title of the game you launched. In the combined edition this takes you back to Rookfall.

## Console

**Rookfall** — At the title, hold the backtick key, type `papaj`, release the key, then tap it once. Enter `aurelia` or `floor 30` from the title or inside a solo dungeon to preview the encounter. Escape returns to the dungeon without granting a win. On touchscreens place four fingers on the title rook. Lift them and swipe from the rook left, right, up and down in that order. Tap the rook. Four fingers toggle the console after that.

**Slipstream** — Press backtick, or touch with four fingers in the menu or while paused. Enter a command without a slash.

| Command | Result |
| --- | --- |
| `aurelia` | Start at Sova’s desk and continue into the theft |
| `theft` | Start at the Ytterbium locker |
| `flight 30` or `floor 30` | Play Last Light in practice |
| `floormart` | Browse guns and try ordering with a practice wallet |
| `missile` | Board the first missile and hold E to pull its airburst module |
| `boss` | Fight Cathedral with a rail lance |
| `gunship` | Practise boarding and stealing a minigun |
| `ending` | Preview the extraction and the final results screen |
| `exit` | Return to the menu and leave practice |
| `help` | List commands in the console |

The ending preview uses its own autosave, bank and scores under `Slipstream-preview`. Enter the preview again to continue that run. Console flight jumps stay in temporary practice mode.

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

For the official single-file releases, use [Linux instructions](tooling/rookfall-linux.md). On Windows cross-build with `make -f tooling/windows.mk -j8`, then use `bash tooling/rookfall-win-bundled.sh /path/to/rookfall-0.24.0 /path/to/rookfall-0.25.0 /path/to/out /path/to/scratch`. See [Android packaging](tooling/android/README.md) and [WebGL builds](tooling/web/README.md) for the other targets.

### Editing Sova’s movement

The game ships with the evaluated movement, so Blender is optional. To create a fresh rig use Blender 4.5 from the source root. The first command generates the rig and its initial export. After editing the saved action use just the second command and rebuild the game.

```sh
blender -b --factory-startup --python-exit-code 1 -P tooling/sova.py
blender -b work/sova/outputs/Sova-Departure.blend --python-exit-code 1 -P tooling/export_sova.py
make -j4
```

Keep frames 1–771 at 60 fps. The mannequin shows contact and timing. The game draws Sova’s suit, helmet and equipment over those controls. Move the control bones in Pose Mode. Their locations are in deck space, including the two shoes. The Attitude control stores body yaw, head yaw and nod. Keep control names intact. Set `SOVA_MOTION` to test an export elsewhere before replacing `assets/sova.motion`.

Floor 30 uses 14 cleaned drawings in `tooling/rookfall/relia_frames.hpp`. The offline importer in `tooling/relia_atlas.cpp` uses the 12 full-body exports and two expressions from the earlier close-ups. The artist’s legs, ankle wraps and shoes stay planted across all poses. Rebuild with libpng and a folder containing the PNGs in their original filenames.

```sh
mkdir -p work/relia
c++ -std=c++17 -O2 tooling/relia_atlas.cpp -lpng -o work/relia/bake
work/relia/bake /path/to/exports tooling/rookfall/relia_frames.hpp work/relia
```

The 3D scene uses the project’s Relia character. To repack the original model and face textures, run `python3 -B tooling/relia.py /path/to/Relia.glb` with NumPy and FFmpeg installed.
