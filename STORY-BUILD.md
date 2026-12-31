# Rookfall + Slipstream for Linux

Extract the archive and keep both executables in the same folder. Run `./Rookfall`. Complete one normal solo campaign. The next time you open the title menu, select **Slipstream** under **Enter Dungeon**. It starts the flight campaign or continues the last one. The unlock belongs to the crossover profile. Practice, sandbox and co-op victories do not unlock it.

**Preview** runs the ending and transition immediately. Run `./Preview-ending.sh` or `./Rookfall --preview-ending`. Esc closes the preview before the transition. In Slipstream, press Space to skip the opening scene.

The automatic story ending awaits its narrative trigger. Starting the crossover with `./Rookfall --story-ready` arms the transition for a solo victory in that session. Ordinary victories unlock the title option and keep you in Rookfall.

## Profiles

The crossover uses SDL preferences under `aridlin/rookfall-story` and `Aridlin/Slipstream-story`. The two original games keep their own profiles. Running the included `./Slipstream` directly uses the normal standalone profile.

Both executables depend on system libraries. Install SDL2, libopusfile, libopus, GLESv2, libepoxy, libpng, FreeType, liblzma and a recent GNU C++ runtime. Slipstream needs an OpenGL 3.3 core context. Its optional data sharing uses libcurl.so.4.

## Rebuild and verify

The crossover build takes a local Rookfall 0.24.0 source checkout. It writes a separate copy of the affected translation unit and headers into the requested build directory. It leaves the source checkout untouched. In the Slipstream source tree run

```sh
make -j4
python3 -B tooling/story.py /path/to/rookfall-0.24.0 work/story
cp outputs/Slipstream work/story/
work/story/Rookfall --verify-menu
work/story/Rookfall --verify-handoff
```

The first check exercises defeat, victory, profile reload and mouse and keyboard selection. The second runs the victory renderer and transition, then hands control to an offscreen Slipstream flight. Both checks run without an interactive window.
