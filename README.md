# Deceptus Engine

[![Windows](https://github.com/varnholt/deceptus_engine/actions/workflows/windows.yml/badge.svg)](https://github.com/varnholt/deceptus_engine/actions/workflows/windows.yml)
[![Linux](https://github.com/varnholt/deceptus_engine/actions/workflows/linux.yml/badge.svg)](https://github.com/varnholt/deceptus_engine/actions/workflows/linux.yml)
[![macOS](https://github.com/varnholt/deceptus_engine/actions/workflows/macos.yml/badge.svg)](https://github.com/varnholt/deceptus_engine/actions/workflows/macos.yml)
[![WASM](https://github.com/varnholt/deceptus_engine/actions/workflows/wasm.yml/badge.svg)](https://github.com/varnholt/deceptus_engine/actions/workflows/wasm.yml)
[![Switch](https://github.com/varnholt/deceptus_engine/actions/workflows/switch.yml/badge.svg)](https://github.com/varnholt/deceptus_engine/actions/workflows/switch.yml)

A C++23/Lua-based platformer game engine<br>
Levels are drawn in Tiled, enemies and cutscenes are scripted in Lua, and the engine renders them
with deferred lighting, baked ambient occlusion, water, weather and parallax. Box2D does the game
physics, SFML the rendering, SDL the game controller support.

**Five platforms from one code base:** Windows, Linux and macOS as native builds, the browser as
WebAssembly without a plugin, and the Nintendo Switch as unsigned homebrew.

[Play it in your browser on itch.io](https://deceptus.itch.io/deceptus), or
[grab a build](#get-a-build) for your platform.

![](doc/screenshots/gameplay.gif)

The clip is also available as an [MP4](doc/screenshots/gameplay.mp4) at full resolution.


# Get a Build

Every push to `master` is built for all five platforms, and each platform puts its build on the
[latest release](https://github.com/varnholt/deceptus_engine/releases/latest). These links always
give you the newest successful build and need no GitHub account:

|Platform|Download|
|-|-|
|Windows|[deceptus-windows.zip](https://github.com/varnholt/deceptus_engine/releases/latest/download/deceptus-windows.zip)|
|Linux|[deceptus-linux.zip](https://github.com/varnholt/deceptus_engine/releases/latest/download/deceptus-linux.zip)|
|macOS|[deceptus-macos.zip](https://github.com/varnholt/deceptus_engine/releases/latest/download/deceptus-macos.zip)|
|Web|[deceptus-wasm.zip](https://github.com/varnholt/deceptus_engine/releases/latest/download/deceptus-wasm.zip)|
|Nintendo Switch|[deceptus-switch.zip](https://github.com/varnholt/deceptus_engine/releases/latest/download/deceptus-switch.zip)|

The desktop archives contain the executable next to the `data/` directory. On Linux and macOS the
shared libraries come along in `lib/` with a `run.sh` that points the loader at them, so start
those through `run.sh`. The web archive holds the Emscripten output and needs a server that sends
the `COOP`/`COEP` headers described under [Web (WebAssembly)](#web-webassembly). The Switch
archive is a single self-contained `deceptus.nro` with the assets embedded as romfs — it needs a
console running custom firmware, and it has to be started in title takeover mode, as described
under [Nintendo Switch (homebrew)](#nintendo-switch-homebrew).

The release page labels every file with its build number, commit and time, e.g.
`Windows, build 812, da7e198d, 2026-12-03 05:38 UTC`, and `build.txt` in the archive says the same
with the commit's message and a link to the build. The game's title menu shows the build number.
The platforms build independently, so their files on the release can come from different commits
for a while.

For a Steam Deck, the bench's **Release** page installs the Linux build over ssh and adds it to
Steam's library with its artwork (see [tools/bench/README.md](tools/bench/README.md#steam-deck)).


# Inside the Engine

## From Tiled to a Rendered Level

Levels are drawn in [Tiled](https://www.mapeditor.org). Tile layers carry the art, object layers
carry everything else: rooms, enemies, lights, doors, ropes, dialogues, conveyor belts, dust
emitters — every one of the 39 mechanisms is a rectangle with a handful of custom properties. There
is no export step: the engine parses the `.tmx` when it loads the level and keeps watching the file
while it runs, so saving in Tiled reloads the running game on its own.

![](doc/screenshots/tiled_level.png)

What the engine makes of it: tile layers sorted by their `z` property rather than by their order
in the file, deferred lighting on top of ambient occlusion baked per level, animated water and
waterfalls, weather, and parallax layers front and back.

![](doc/screenshots/screenshot.png)

## The Box2D Debug View

`F1` draws the Box2D world straight over the running game: the static collision chains the level
is built from, every body and fixture currently on screen, hitboxes, the sensor rects enemies
watch through, and the room rectangles the camera clamps itself to. Each body also carries a
velocity vector that runs from red at a standstill to yellow at full tilt.

![](doc/screenshots/debug_physics_bodies.png)

Joints are drawn as well, so a spike ball on a chain shows the anchors it swings around.

![](doc/screenshots/debug_physics_joints.png)

## Tuning the Game While It Runs

Physics and camera behaviour are not compiled in. `F7` and `F3` open configuration windows beside
the game; every value takes effect on the next frame, pointing at a setting explains what it does,
and the `File` menu writes the values back to the json the game reads at startup.

|Physics (`F7`)|Camera (`F3`)|
|-|-|
|![](doc/screenshots/physics_configuration.png)|![](doc/screenshots/camera_configuration.png)|

## Seeing What a Frame Costs

`F10` opens the profiler: wall clock frame period, the split between update and draw, the time
spent handing the frame to the display, and the cpu side submit cost of every render section in
draw order.

![](doc/screenshots/profiling.png)

## The Developer Console

`F12` opens a console that teleports the player to a checkpoint, tile position or room by name,
hands out weapons, items and abilities, and drives the player event recorder. The help panel on
the right narrows down as you type, so it never lists more than you need.

![](doc/screenshots/developer_console.png)

The rest of the development hotkeys — debug overlays, the controller overlay, the log viewer,
gravity flip, ambient light, zoom, and recording and replaying player input — are listed in
[development_hotkeys.md](doc/development_hotkeys.md).

All of this instrumentation is compiled into the desktop builds by default. The web and Switch
builds ship without it, because it is overhead in a build meant to run fast and on the Switch
every report is a write to the sd card. `-DDECEPTUS_DEVELOPMENT_MODE=ON` puts it back for a
profiling run.

## Deceptus Bench

The bench is the engine's toolbox: one program, built with every desktop build and placed next to
the game, with a page for each job around a level and a release. Most pages also run as a command
line, so an IDE's build step or a script can use them.

![](doc/screenshots/bench_run_setup.png)

|![](doc/screenshots/bench_animation_editor.png)|![](doc/screenshots/bench_translations.png)|![](doc/screenshots/bench_release.png)|
|-|-|-|
|Sprite animations play while their frames, origin and timing are edited|Every language side by side with its sources, checked string by string|Deploy, package, or install on a Steam Deck with its Steam artwork|

|Job|Pages|
|-|-|
|Build and run the game on every platform: the desktop, the Linux container, WebAssembly and the Switch emulator, in a chosen level and checkpoint|Run Setup and the toolbar|
|Check a level after a sync from the artists: duplicate names, missing scripts and files; apply their patches|Level Checks, Level Patcher, Level Selector|
|Make art from the maps: rasterized layers, ambient occlusion, normal maps, packed textures, flow fields|Art group|
|Edit animations, cutscenes, eye positions and every configuration file with checks|Animation Editor, Cutscene Editor, Eye Positions, Configuration|
|Convert and level the music, report loudness and peaks|Music Converter, Audio Report|
|Translate the game and collect new strings|Translations|
|Deploy to the folder the game runs from, package a release, install on a Steam Deck, update to the latest build|Release, Update|
|Record gameplay and cut the README and itch.io media from it|Recording|

[tools/bench/README.md](tools/bench/README.md) describes every page and command, and how to build
the bench on its own.


# Documentation

The complete documentation lives in [doc/readme.md](doc/readme.md). The most travelled paths:

|Topic|Where|
|-|-|
|Designing a level|[designing_a_level.md](doc/level_design/designing_a_level.md)|
|Mechanisms, all 39 of them|[mechanisms.md](doc/level_design/mechanisms.md)|
|Enemies|[enemies.md](doc/level_design/enemies.md)|
|Visual effects, lighting and weather|[visual_effects.md](doc/level_design/visual_effects.md)|
|Writing your own enemies in Lua|[lua_interface/readme.md](doc/lua_interface/readme.md)|
|Cutscenes|[cutscene.md](data/scripts/cutscene.md)|
|Development hotkeys|[development_hotkeys.md](doc/development_hotkeys.md)|
|Configuration files|[configuration/README.md](doc/configuration/README.md)|
|The bench, the engine's tools|[tools/bench/README.md](tools/bench/README.md)|


# How to Build

For the three desktop platforms, only a compiler, CMake and the platform's development headers are
needed. SFML 3, SDL 3, Lua 5.4 and GLEW are downloaded and built by CMake via `FetchContent`;
Box2D, ImGui, tinyxml2 and glm are vendored in the source tree.

The engine uses C++23, so the compiler has to be recent. CI builds with gcc 14, MSVC 2022,
Homebrew LLVM, the latest Emscripten and devkitPro's aarch64 toolchain. Anything older than
gcc 13 or Clang 15 will not do.

The desktop builds also build [Deceptus Bench](tools/bench/README.md), the engine's asset tools,
and put `bench` (`bench.exe`) next to the game executable; `cmake --install` installs it next to
the game as well. It is a separate CMake build of `tools/bench` inside the build directory, since
it links SFML statically into one file while the game links it shared, so its first build fetches
and builds its own SFML. `-DBUILD_DEVELOPER_TOOLS=OFF` leaves it out.

[Web](#web-webassembly) and [Nintendo Switch](#nintendo-switch-homebrew) come out of the same
CMake project as the rest, with `EMSCRIPTEN` and `NINTENDO_SWITCH` branches where the platforms
differ. Their cross compilers are not something you install next to a system compiler, so both
builds wrap a container and there is nothing to set up locally.

## Windows
The repository contains a ready-made bench, so there is nothing to build first: clone it, start
`tools/bench/bench.exe` and press **Build**. If the compiler or Git is missing, the bench offers to
install Visual Studio's Build Tools and Git with winget, and then builds.

To build without the bench, with a compiler installed:

```bat
cmake -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

## Linux
```bash
sudo apt-get install -y \
    gcc-14 g++-14 cmake ninja-build \
    libglm-dev \
    libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
    libxkbcommon-dev \
    mesa-common-dev libgl-dev libglvnd-dev \
    libasound2-dev libpulse-dev \
    libogg-dev libvorbis-dev libflac-dev libopenal-dev \
    libfreetype-dev libpng-dev \
    libudev-dev

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=gcc-14 -DCMAKE_CXX_COMPILER=g++-14
cmake --build build --parallel
```

On Windows, the bench's **Build** for Linux builds it inside Docker (`docker/Dockerfile.dev`) and
its **Start** shows the game through WSLg. For a shell in that container, after one such build:

```bash
docker run -it --rm -v "${PWD}:/workspace" -w /workspace deceptus-engine-dev bash
```

To profile the game, or to look for leaks, run it under valgrind from the folder it runs in:

```bash
valgrind --tool=callgrind ./deceptus
valgrind --tool=memcheck --leak-check=yes --show-reachable=yes --track-fds=yes --log-file=memcheck.log ./deceptus
```

## macOS
```bash
brew install llvm glm ninja

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

## Web (WebAssembly)

The web build swaps vanilla SFML for [VRSFML](https://github.com/vittorioromeo/VRSFML) and
renders through WebGL 2. It uses pthreads for audio worklets, which means the page has to be
[cross-origin isolated](https://developer.mozilla.org/en-US/docs/Web/API/Window/crossOriginIsolated) —
opening the generated `.html` from `file://` will not work.

With the Emscripten SDK on `PATH`:
```bash
emcmake cmake -B build_wasm -DCMAKE_BUILD_TYPE=Release
cmake --build build_wasm --parallel
```

On Windows, the bench's **Build** for WebAssembly does the same inside the official
`emscripten/emsdk` Docker image, so no local SDK is needed.

The link step produces `deceptus.html`, `deceptus.js`, `deceptus.wasm` and `deceptus.data`, the
last of which is the whole `data/` directory preloaded into the virtual file system. To play it
locally, the bench's **Start** for WebAssembly starts a small server on
[localhost:9080](http://localhost:9080/deceptus.html) that sends the required `COOP`/`COEP`
headers.

`emscripten/` holds the hosting shell for the published build: `itch_index.html` is a
player-facing page that shows only the canvas, and `coi-serviceworker.js` establishes
cross-origin isolation on hosts that do not send the headers themselves, itch.io among them.

## Nintendo Switch (homebrew)

The Switch build is an unsigned `.nro` for a console running custom firmware. It reuses the
web build's rendering stack — VRSFML over SDL 3 — because vanilla SFML 3 renders through the
fixed-function pipeline and the Switch's mesa/nouveau driver is core profile only. The SDL
video, joystick and audio backends for the platform are carried as patches under `patches/`.

The bench's **Build** for Switch builds it, or from the repository root (bash or PowerShell):

```bash
docker run --rm -v "${PWD}:/workspace" -w /workspace devkitpro/devkita64:20260219 bash docker/build_switch.sh . build_switch_engine
```

Everything runs in the official `devkitpro/devkita64` Docker image, so no local devkitPro
install is needed. The result is a self-contained `deceptus.nro` with the whole `data/`
directory embedded as romfs.

It boots and plays, on a console as well as in an emulator, and audio is silent so far. On
hardware it has to be launched in title takeover mode — hold R while starting a game from the
HOME menu — or it runs out of memory during asset loading.
[doc/switch_build.md](doc/switch_build.md) has the full setup, how to run and script it in
Ryujinx, and how to work on the port itself.


# Contributing

If you're a musician, graphic artist, level designer or programmer, or just want to hang out and
chat, [please join us on Discord!](https://discord.gg/EZpkbGDaWD)


# Credits

|What|Who|
|-|-|
|Artwork|dstar|
|Code|Matthias Varnholt|


# License

Original engine code owned by Matthias Varnholt is available under the
[MIT License](LICENSES/ENGINE-MIT.txt), including use in commercial games.
The [root licensing policy](LICENSE.md) defines the scope and third-party exceptions.

**The Deceptus game content is not included in that grant.** Artwork remains
owned by dstar. Game assets, levels, story, music, sounds and branding retain
their owners' rights; selling or redistributing the game or reusing its reserved
content requires permission unless a valid separate or earlier license permits it.
See [game-content terms](LICENSES/GAME-CONTENT.txt) and [license scope](LICENSES/README.md).

Earlier valid permissions are preserved. Bundled dependencies, generated code
and other authors' contributions keep their respective terms.
