# Lab

Harnesses, measurements and platform experiments that are not part of the engine build. Tools
for preparing game assets live in the workbench (`tools/workbench`), not here.

| Folder | What it is for |
|-|-|
| `android_webview` | Runs the WASM build inside an Android app, so the game ships as an `.apk` |
| `extract_translations` | Collects every translatable string from C++, Lua and TMX into `data/locale/<locale>.json` |
| `headtorch_helmet_offset` | Drives the running game to check the head torch helmet in place; the eye data itself comes from the workbench |
| `map_render` | Turns a level's mesh and rooms into a pixel art map; `drive_desktop.py` is the desktop driver the tests use |
| `media_assets` | Derives the publishable media, such as stills and the README screenshot, from one lossless gameplay recording |
| `mobile_controls` | An index page for the WASM build with touch controls, for phones |
| `record_gameplay` | Launches the game and records it with ffmpeg; the source of `media_assets` |
| `render_regression` | Captures and compares the catacombs, to prove a render change visually neutral |
| `rope_render_check` | Visits every rope in the catacombs and captures it, to check rope sprite changes |
| `switch_fbo_probe` | A tiny Switch program that probes framebuffer support of the GL driver |
| `switch_smoke` | The Switch toolchain canary and the Ryujinx drivers the Switch tests use |
| `tile_opacity` | Offline tile opacity analysis and render benchmarks behind the profiling UI's figures |
| `tmx_lint` | Reports object names used twice in one map, which the engine would resolve to the wrong object |
| `tmx_verify` | Checks that catch a level sync from `deceptus_game` breaking script references or assets |
| `wasm_browser_test` | Serves the WASM build with the headers it needs, for `tests/wasm` and by hand |

Folders with a `pyproject.toml` are `uv` projects: `uv run --project lab/<folder> python <script>`.
