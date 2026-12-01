# Lab

Harnesses and platform experiments that are not part of the engine build. Tools for preparing
game assets live in the workbench (`tools/workbench`), not here; one-off probes and
investigations do not stay once their question is answered.

| Folder | What it is for |
|-|-|
| `android_webview` | Runs the WASM build inside an Android app, so the game ships as an `.apk` |
| `desktop_driver` | Starts the desktop build, sends it keys and console commands and captures the window |
| `media_assets` | Derives the publishable media, such as stills and the README screenshot, from one lossless gameplay recording |
| `mobile_controls` | An index page for the WASM build with touch controls, for phones |
| `record_gameplay` | Launches the game and records it with ffmpeg; the source of `media_assets` |
| `switch_smoke` | The Switch toolchain canary and the Ryujinx drivers the Switch tests use |
| `tmx_lint` | Reports object names used twice in one map, which the engine would resolve to the wrong object |
| `tmx_verify` | Checks that catch a level sync from `deceptus_game` breaking script references or assets |
| `wasm_browser_test` | Serves the WASM build with the headers it needs, for `tests/wasm` and by hand |

Folders with a `pyproject.toml` are `uv` projects: `uv run --project lab/<folder> python <script>`.
