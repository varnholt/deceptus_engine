# Configuration files

The engine reads its settings and tuning values from the json files in `data/config/`. This page
lists them, says who is expected to edit each one, and explains where the game looks for them.

## Files

| File | Configures | Edited by | Reference |
|------|------------|-----------|-----------|
| `achievements.json` | Display name and description per achievement id | Designer data | [achievements_and_treasures.md](achievements_and_treasures.md) |
| `camera.json` | How the camera follows the player: easing, lead, focus zone, panic lines | Designer data, also saved by the camera window (`F3`) | [camera.md](camera.md) |
| `controls.json` | Keyboard and controller bindings | Player setting, written by the controls menu | [controls.md](controls.md) |
| `footsteps.json` | Footstep samples and volume per surface, default surface | Designer data | [footsteps.md](footsteps.md) |
| `game.json` | Window and view size, fullscreen, brightness, vsync, volumes, text speed, rumble, pause mode | Player setting, written by the options menus | [game.md](game.md) |
| `game_release.json` | Nothing: no code reads or copies it | Unused | [game.md](game.md) |
| `levels.json` | Ordered level list; save files and demos refer to levels by position | Designer data | [levels.md](levels.md) |
| `menu_transitions.json` | Whole-screen transitions between menu pages | Designer data | [menu_transitions.md](menu_transitions.md), [../menu_transitions.md](../menu_transitions.md) |
| `menus.json` | In-game menu slide times, inventory icon positions | Designer data | [menus.md](menus.md) |
| `physics.json` | Box2D gravity and step, player movement, jumps, dash, wall jump, water | Designer data, also saved by the physics editor (`F7`) | [physics.md](physics.md), [../game_physics/readme.md](../game_physics/readme.md) |
| `player_headtorch.json` | Head torch beams and their dust, flicker, jitter and tilt effects | Designer data | [player_lights.md](player_lights.md) |
| `player_light.json` | The light that always surrounds the player | Designer data | [player_lights.md](player_lights.md) |
| `savestate.json` | Seed for the save slots | Seed only; the game writes the user copy | [savestate.md](savestate.md) |
| `splash.json` | Startup splash animation built from a psd file | Designer data | [splash.md](splash.md), [../splash_screen.md](../splash_screen.md) |
| `treasures.json` | Display name and description per treasure id | Designer data | [achievements_and_treasures.md](achievements_and_treasures.md) |
| `tweaks.json` | Controller stick thresholds and camera pan speed and range | Designer data | [tweaks.md](tweaks.md) |

## How files are found

There are two places a config file can come from:

- **Bundled data.** `data/config/<name>` below the working directory, read through the asset
  source, so packed asset archives work the same way as loose files.
- **The user's settings directory.** `GamePaths::getPreferencesFile(name)` in
  `src/framework/tools/gamepaths.cpp` resolves `<game data dir>/settings/<name>`.

The game data directory (`GamePaths::getGameDataDir`):

| Platform | Directory |
|----------|-----------|
| Windows | `%APPDATA%\deceptus`, or `%USERPROFILE%\.deceptus` if `APPDATA` is not set |
| Linux, macOS | `~/.local/share/deceptus` |
| Switch | `sdmc:/switch/deceptus` |
| Web | `/deceptus` on the IDBFS mount, synced to browser storage after writes |

Builds with `DEVELOPMENT_MODE` use `deceptus-dev` instead of `deceptus`, so development runs do not
touch a player's settings or saves.

### Files copied to the settings directory

`getPreferencesFile` checks the settings directory each time it is called. If the file is missing
there, it copies `data/config/<name>` into it. An existing user file is never overwritten or merged
with the bundled one, so new keys in the bundled file do not reach players who already have a copy;
the reader's defaults apply for those keys instead.

Only these files go through `getPreferencesFile`. For them the game reads and writes the user copy
only; the bundled file is just the seed.

| File | Read by | Written when |
|------|---------|--------------|
| `game.json` | `GameConfiguration::getInstance` via `deserializeFromFile` | On first run (see below), and when options change in the menus |
| `controls.json` | `InputConfiguration::getInstance` | When the player saves bindings in the controls menu. If even the user file cannot be opened, the built-in defaults are written to it |
| `controls_controller_<guid>.json` | `GameControllerIntegration`, when a controller connects | When bindings are saved for that controller. There is no bundled default; the file only exists in the settings directory |
| `savestate.json` | `SaveState::deserializeFromFile` | At a checkpoint, on a level transition and when a slot is deleted. On death only the current slot's player stats are rewritten. Nothing is written in demo mode |

### game.json and game_release.json

The game only ever reads `game.json` (the user copy). `game_release.json` is not referenced by any
source file, script or build file, and is not copied anywhere.

On first run (no user `game.json` existed before startup) the game seeds the copy and then
overrides `fullscreen` and `audio_volume_master` before writing it back at once: a
`DEVELOPMENT_MODE` build starts windowed with master volume 0, any other build starts fullscreen
with master volume 100. The shipped values of those two keys therefore never take effect.

### savestate.json

`data/config/savestate.json` is never read for play. It is copied to
`<game data dir>/settings/savestate.json` the first time the save state is needed (the main menu,
the file select menu or `Game::goToLastCheckpoint`), and from then on that copy is both read and
written. Deleting the user copy makes the game seed it again from the bundled file.

### Bundled-only files

All other files are read from `data/config/` only and have no user copy:

- read-only: `achievements.json`, `footsteps.json`, `levels.json`, `menu_transitions.json`,
  `menus.json`, `player_headtorch.json`, `player_light.json`, `splash.json`, `treasures.json`,
  `tweaks.json`
- written by development tools: `physics.json` (physics editor, `F7`) and `camera.json` (camera
  window, `F3`). Both save to `data/config/*.json` relative to the working directory, which is the
  deploy folder the game runs from, not the source tree. Copy the file back to the repository to
  keep a change. In a build that reads from a packed asset archive, the saved file is not read back.
