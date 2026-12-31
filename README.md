# Slipstream

[Download Slipstream for Linux x86-64](https://github.com/aridlin/Slipstream/releases/latest/download/Slipstream-Linux-x86_64.tar.gz)

You’re Sova, a Ukrainian special forces deserter. Six supply flights stand between you and the border. Get to the open cargo ramp before the aircraft under your boots comes apart.

![A jump between a running jet and a flying wing](docs/flight.png)

## First crossing

Extract the Linux archive and run `./Slipstream`. The native C++20 executable embeds the game data and plays offline. It needs SDL2, libepoxy, OpenGL 3.3 core, FreeType, libpng and a recent GNU C++ runtime. The published binary targets glibc 2.38 or newer and libstdc++ with GLIBCXX_3.4.32. For older systems, build from source.

Pick **Sport** for 9 transfers per stage, **Rush** for 13 or **Redline** for 17. The timer starts on your first move. Aim for the double arrows on the nose and jump to one side of the next jet’s vertical fin. Hold Space to glide. Use Shift late in the jump to close a wide gap. Your speedometer measures speed relative to the formation.

A shallow miss rolls into a fast step up. A deeper catch costs more speed. Press jump during a pull-up to vault straight off the lip. Three clean fast transfers store an extra burst. Cross the middle of a flying wing at speed for another way to charge it. Jump from a tiltrotor for extra height.

![The open cargo ramp on approach](docs/approach.png)

**Run inside the cargo hold** to finish a stage. Faster times and clean landings pay extra scrap. The first, third and fifth crossings lead to Lev’s airborne salvage stall. Buy equipment, reroll the stock or save for later. The other supply stops offer medical supplies or scrap. At full health the medical option gives you a plate that absorbs one hit. The sixth transport is your way out.

![Lev’s airborne salvage shop](docs/shop.png)

## A moving target

The first two legs of the journey are free of enemies. Starting on stage three, shoot incoming FPV drones, intercept a fixed-wing Kite, or let a Brood get close enough to release its two drones. The LOCKED warning means the attacker has committed. Jump, fire or discharge an EMP.

- Drones can break a light frame under you. Flying wings, tiltrotors and helicopter cargo are vulnerable.
- A missile can destroy any occupied crossing platform. The extraction aircraft stays intact. If the deck breaks, there’s a short window to jump clear.
- Jump above a close-passing Kite or missile and hold **E** to ride it to the next deck. Press **Space** to launch early. Boarding earns three scrap and charges a spare burst.
- Your standard riveter is automatic. The scattergun can clear multiple close targets and the rail lance pierces a line. Each new purchase replaces the equipped weapon.

![A Brood approaching the formation](docs/pursuit.png)

## Colour themes

Choose **Theme** on the main menu or pause screen, or press **T** at any time to cycle through Orange, Blue, Mint, Violet and Mono. The change applies immediately to the aircraft, suit, weapons, shop and interface. The sky stays grayscale. The game remembers your choice between launches.

![Blue theme in the main menu](docs/blue.png)

## Controls

| Input | Action |
| --- | --- |
| WASD, mouse | Run, strafe and look |
| Space | Jump, hold to glide, tap again with kick jets |
| Shift, Ctrl | Directional burst, dive |
| Left mouse | Fire |
| Q or right mouse | EMP within 16 metres |
| E | Hold to catch a passing wing or missile in midair |
| 1–3, R, Enter in the shop | Buy an item, reroll, depart |
| 1 or 2 at a supply stop | Medical supplies or scrap, then depart |
| Esc | Pause, inspect equipment or resume |
| R in flight | Restart the whole run on this seed |
| N in the menu | New seed |
| T | Cycle the colour theme |
| B, M, F11 | Toggle music, all audio, fullscreen |

## The beacon

Gear and scrap last one run. Each completed stage banks parts for a rescue beacon. At 6 parts you start with three scrap. At 12 you gain a starting heart. At 24 each new run starts with a rescue line that saves one fall. Crossings, beacon parts and best full-run times persist in SDL’s user preferences folder under `Aridlin/Slipstream`.

To revisit a formation, use its hexadecimal seed. For example, `./Slipstream --seed 00000035 --difficulty 2` starts with Redline selected. The difficulty values are 0, 1 and 2. Aircraft already move before takeoff, so departure timing matters.

## Sound and artwork

The 48 kHz score plays 68 acoustic one-shots. The harmony draws on the historic [Folia ground from Corelli’s Op. 5, No. 12](https://imslp.org/wiki/Violin_Sonata_in_D_minor%2C_Op.5_No.12_%27La_Folia%27_%28Corelli%2C_Arcangelo%29), first published in Rome in 1700 by Gasparo Pietra Santa. New piano, string and brass parts respond to speed and landing chains. Bursts, catches and kills trigger musical gestures. Lev dances to a separate 96 BPM swing arrangement.

- [Instrument credits and sample sources](assets/band/SOURCES.txt) cover VCSL, VSCO 2 Community Edition and Virtuosity Drums. [Field recordings and foley](assets/audio/SOURCES.txt) include real footsteps on metal, turbines, rotor noise, wind, a nailer and fireworks. The samples are CC0.
- The [military transport by tevy](https://tevy.dev/models/military-transport) uses [modified CC0 geometry](assets/TRANSPORT.txt) with a new cargo interior, opened ramp and moving flight surfaces.
- [Drone by NateGazzard](https://poly.pizza/m/DNbUoMtG3H), [Predator Drone by sftwr314r8](https://poly.pizza/m/3Eio09miiAF) and [Missile by Poly by Google](https://poly.pizza/m/dPVCvXP-S58) are adapted under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). [Model credits and changes](assets/THREATS.txt).
- [DayTimeShows](https://sketchfab.com/DayTimeShows) created the bonus character model. [Attribution and adaptations](assets/RUNNER.txt).
- The Dither Press broken-stripes atlas from Signal Geometry drives the four-ink shading and monochrome sky. [Barlow Condensed](assets/Barlow-LICENSE) and [IBM Plex Mono](assets/Plex-LICENSE) use the SIL Open Font License.

## Build and test

Use GNU Make, a C++20 compiler with GNU assembler support, pkg-config, GLM headers and development packages for SDL2, libepoxy, FreeType and libpng. From the repository root run

```sh
mkdir -p work/tmp work/cache
export TMPDIR="$PWD/work/tmp" XDG_CACHE_HOME="$PWD/work/cache"
make -j4
./outputs/Slipstream
```

The tests use SDL’s offscreen video driver with an OpenGL context and dummy audio. Run `make test` to check moving-deck contact, shallow and deep catches, weapon and boarding behavior, score playback, seeded navigation, a six-stage input replay, shop transitions and profile reload. Test data and captures go to `work/`.

```sh
work/pilot 1 100
work/campaign 1 2
SLIPSTREAM_RENDER_ALL=1 outputs/Slipstream --verify campaign
```

The first command plans 100 formations on each difficulty. The second runs a Redline campaign. The final command renders every tick of the six Sport tapes created by `make test`.

The simulation runs at 144 Hz. Collision uses moving hull sections, wing profiles, engine bodies and deck volumes. Rotor blades, cables and distant traffic are scenery. Animated control surfaces keep a neutral collision profile. Enemy impacts use arcade damage rules.

All meshes required for the native build are included. Optional asset tools live in `tooling/`. After installing the pinned Three.js dependency there, `node tooling/export.mjs` rebakes the jets and helicopters. For the transport, pass the [original v1 GLB](assets/TRANSPORT.txt) and `assets/transport.bin` as arguments to `node tooling/transport.mjs`. With Python 3 and NumPy, `python3 tooling/threats.py` rebakes the credited enemy meshes.
