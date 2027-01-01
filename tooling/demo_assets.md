# Private build asset inventory

This is a technical inventory of the 0.9 working tree and Linux builds on 1 January 2027. It records local evidence. It does not certify commercial rights.

## Exclude the hidden avatar from the commercial demo

Both private Linux executables contain the complete 44,412-byte runner.bin asset. Its SHA-256 is `3a0ef0d642a41c59d2afa58a48279901a03e058f01c429b04674b545d8ea68c4`. RUNNER.txt credits DayTimeShows. No separate character authorization was found in the tree.

For the demo use a separate build directory. Exclude the import in src/runner.cpp and both selection paths in src/console.inc and src/main.cpp. Replace the avatar-specific test paths with checks of ordinary pilot selection. The WebAssembly embed generator scans every src/*.cpp file independently of the link list. Check the generated source and final files for the packed asset as well as command strings. Preserve existing standalone builds and saves.

## Resolve source records before choosing demo material

- The README credits Signal Geometry's Dither Press for the 72 × 48 press.png atlas. No accompanying source terms or generator were identified. Confirm the source or supply a fresh atlas.
- Record the origin of Slipstream.png and the supplied Aurelia model, textures and Rookfall drawings. Check which Rookfall assets actually enter the standalone demo. The atlas and baked fallback are different files.
- Keep the Barlow and Plex font notices, the three enemy model credits in assets/THREATS.txt and transport attribution in assets/TRANSPORT.txt alongside any build using those assets.
- Preserve the recording sheets for all 78 effect and 68 instrument samples. The two Kenney voice clips live separately in src/dialogue_pcm.hpp. Their source is also in assets/audio/SOURCES.txt. Review the unused earlier footstep and impact entries before pruning anything.
- Linux preview archives include the model, font and recording notices. The raw executables and web interface expose recording notices. Check model and font notice delivery for raw updates, combined Rookfall builds, install targets and the web demo. Verify the actual packaged contents on each platform.
