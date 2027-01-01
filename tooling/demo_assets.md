# Private build asset inventory

This inventory records local evidence from 1 January 2027. Commercial rights review remains open.

## Hidden avatar

Both 0.9 Linux executables contained the complete 44,412-byte runner.bin asset. Its SHA-256 is `3a0ef0d642a41c59d2afa58a48279901a03e058f01c429b04674b545d8ea68c4`. RUNNER.txt credits DayTimeShows. No separate character authorization was found in the tree.

0.95 disables the asset and both selection paths at compile time for SLIPSTREAM_PLAYTEST, SLIPSTREAM_DEMO and SLIPSTREAM_STEAM. The ordinary standalone branch retains its existing handling and attribution. WebAssembly now conditionally embeds the asset in its own translation unit. The global source scanner skips it.

Build preview and store variants in fresh output trees. Run `python3 -B tooling/verify_assets.py` with the executable, unpacked delivery, final archive and any generated web embed source as arguments. The check rejects the known model signature, its notice, command text and related code markers. It cannot certify unrelated assets, substitutions or ownership. The private preview verifier and Linux packager call this check as well.

## Resolve source records before choosing demo material

- The README credits Signal Geometry's Dither Press for the 72 × 48 press.png atlas. No accompanying source terms or generator were identified. Confirm the source or supply a fresh atlas.
- Record the origin of Slipstream.png and the supplied Aurelia model, textures and Rookfall drawings. Check which Rookfall assets actually enter the standalone demo. The atlas and baked fallback are different files.
- Keep the Barlow and Plex font notices, the three enemy model credits in assets/THREATS.txt and transport attribution in assets/TRANSPORT.txt alongside any build using those assets.
- Preserve the recording sheets for all 78 effect and 68 instrument samples. The two Kenney voice clips live separately in src/dialogue_pcm.hpp. Their source is also in assets/audio/SOURCES.txt. Review the unused earlier footstep and impact entries before pruning anything.
- Linux preview archives include the model, font and recording notices. The raw executables and web interface expose recording notices. Check model and font notice delivery for raw updates, combined Rookfall builds, install targets and the web demo. Verify the actual packaged contents on each platform.

## Demo packaging check

Run `python3 -B tooling/verify_assets.py --demo PATH...` on the generated web embed source, the actual binaries, a clean unpacked directory and the final ZIP or tar archive. Run `python3 -B tooling/test_verify_assets.py` to test the filter itself. The ordinary private preview check retains its earlier scope.

The additional check refuses file names, generated C++ imports and 24-byte fragments from four pending assets. The fragments begin eight bytes after the first PNG IDAT marker or 44 bytes into the model. This checks exact embedded data without requiring the originals in the build tree. Re-encoding, altered models, nested archives and other artwork require separate review. Check nested packages directly. A successful scan cannot establish rights.

| Pending file | SHA-256 of local source |
| --- | --- |
| press.png | `8a69a60589aafff469d287abb699b7a3cca8e92a31132059652eb8fc5ae8cb22` |
| Slipstream.png | `4df2c28814480a36d56b7a03faf010894763288b136a055d4d7a3167687778ff` |
| aurelia.xz | `65440c9bbada6c0fb7e17b02d99466a97f55cbeb077e75b6e8b796dc1098e371` |
| rookfall.png | `3a8cca49e157799068a0778c037436052f47856099b9ee3b4e4c1b71082bc1ed` |
