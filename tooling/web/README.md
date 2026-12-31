# Slipstream for WebGL 2

The browser target uses the C++ simulation and SDL2 renderer with a browser animation frame loop. It needs WebAssembly and WebGL 2. A click or tap allows the browser to start audio. Mouse look uses pointer lock where available. Pages embedding the game should permit pointer lock.

## Build

Start from the Slipstream root on Linux. Use a separate build directory on a drive with room for an Emscripten ports cache. Install Emscripten 7.0.0, GNU Make, CMake, Ninja, curl, GLM headers, Python 3.12 or newer and FFmpeg with libopus. The Rookfall 0.24.0 source tree provides the audio library build. Set `GLM_DIR` to the directory containing `glm.hpp` if needed.

```sh
source /path/to/emsdk/emsdk_env.sh
export EM_CONFIG="$EMSDK/.emscripten"
bash tooling/web/build.sh /path/to/rookfall-0.24.0 /path/to/build
```

The build downloads the pinned XZ and audio sources when needed. To reuse verified local archives set `WEB_ARCHIVES` to their folder. Copy the three files in `/path/to/build/dist` into a `slipstream/` subdirectory of the site. Serve `.wasm` as `application/wasm`. Update the JS and Wasm files together.

## Launch and verify

- `slipstream/index.html` opens the standalone menu.
- `?story=1` starts or continues the story profile.
- `?story=1&black-sun=1` starts with the room scene. Adding `&preview=1` keeps the save untouched.
- `return` accepts the parent directory or its `index.html` or `play.html` on the same origin. The default is `../index.html`. A versioned site at `native-<12 hex digits>/slipstream/` returns to the site above the version directory.

The browser keeps checkpoints and settings in local storage. With storage blocked, progress lasts until the page closes. The browser build sends no telemetry.

For local verification use Node and Playwright's Chromium. Set `CHROME` to an installed Chrome executable if needed. Run from a scratch directory to keep the test screenshots there. The second argument can be omitted when Playwright is installed in the project.

```sh
node /path/to/Slipstream/tooling/web/check.cjs /path/to/build/dist /path/to/node_modules/playwright
node /path/to/Slipstream/tooling/web/check.cjs /path/to/build/dist /path/to/node_modules/playwright --touch
```
