# Lab

Harnesses and platform experiments that are not part of the engine build. Tools for preparing
game assets live in the bench (`tools/bench`), not here; one-off probes and
investigations do not stay once their question is answered.

| Folder | What it is for |
|-|-|
| `android_webview` | Runs the WASM build inside an Android app, so the game ships as an `.apk` |
| `desktop_driver` | Starts the desktop build, sends it keys and console commands and captures the window |
| `mobile_controls` | An index page for the WASM build with touch controls, for phones |
| `switch_smoke` | The Switch toolchain canary and the Ryujinx drivers the Switch tests use |
| `waterfall_testbed` | Shows the waterfalls in their rooms and edits their shader live, several versions side by side |
| `wasm_browser_test` | Serves the WASM build with the headers it needs, for `tests/wasm` and by hand |

Folders with a `pyproject.toml` are `uv` projects: `uv run --project lab/<folder> python <script>`.
