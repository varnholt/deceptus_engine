# game.json and game_release.json

`game.json` holds the player's settings: window and view size, fullscreen, brightness, vsync,
audio volumes, text speed, rumble, pause behaviour, language and render quality. The game writes it
whenever the player changes a setting in the options menus, so it is a player setting file, not
designer data. `data/config/game.json` is only the bundled default that seeds the player's own copy.
`data/config/game_release.json` is not read by anything (see [Keys not in sync](#keys-not-in-sync)).

Read by: `GameConfiguration::deserialize` via `GameConfiguration::deserializeFromFile` and
`GameConfiguration::getInstance` in `src/game/config/gameconfiguration.cpp`.
Written by: `GameConfiguration::serializeToFile` (same file), called from `src/game/game.cpp`,
`src/menus/menuscreenaudio.cpp`, `src/menus/menuscreengame.cpp` and on the first run.

## Where the file lives

- The game reads and writes `<settings dir>/game.json`, resolved by `GamePaths::getPreferencesFile`
  in `src/framework/tools/gamepaths.cpp`. The settings dir is `%APPDATA%\deceptus\settings` on Windows,
  `~/.local/share/deceptus/settings` on Linux and macOS, `sdmc:/switch/deceptus/settings` on the Switch
  and `/deceptus/settings` (IndexedDB backed) on the web. Builds with `DEVELOPMENT_MODE` use a
  `deceptus-dev` folder instead, so development and release builds never share settings.
- When the file does not exist there, it is copied from `data/config/game.json` (only if missing; an
  existing file is never overwritten or merged with the bundled one).
- First run (no `game.json` in the settings dir before startup): after loading the copied default,
  `fullscreen` and `audio_volume_master` are replaced and the file is written straight back.
  `DEVELOPMENT_MODE` builds use windowed and master volume 0, other builds fullscreen and master
  volume 100. The bundled values of these two keys therefore never take effect.
- The fullscreen resolution is not stored; it comes from the desktop mode (1280x720 on the Switch,
  the browser viewport on the web).

## GameConfiguration

All keys sit inside one `GameConfiguration` object.

Every key is optional and read only when present, inside one `try` block, so a missing key keeps its
previous value (the default, or the desktop size for the windowed size) and a file naming only some
keys is laid over the loaded settings. A value of the wrong type throws; the exception is logged and
every key after it in the read order keeps its previous value. A launch configuration can override
any of these keys for one run without saving them; see [Launch Configuration](../launch_configuration.md).

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `windowed_width` | int | desktop width | pixels, clamped to at least 640 | Window width when not fullscreen. |
| `windowed_height` | int | desktop height | pixels, clamped to at least 360 | Window height when not fullscreen. |
| `view_width` | int | 640 | pixels | Width of the game's logical view (world pixels on screen); used by the camera, effects and render targets. |
| `view_height` | int | 360 | pixels | Height of the logical view. Keep the same aspect ratio as the window. |
| `fullscreen` | bool | false (first run: see above) | | Start fullscreen at the desktop resolution. |
| `brightness` | float | 0.5 | 0.0 to 1.0 (menu steps 0.01) | Gamma correction: gamma = 2.2 - (brightness - 0.5). |
| `vsync` | bool | true | | Vertical sync. |
| `audio_volume_master` | int | 100 (first run: see above) | percent, 0 to 100 | Multiplies the music and sound effect volumes. |
| `audio_volume_sfx` | int | 100 | percent, 0 to 100 | Sound effect volume. |
| `audio_volume_music` | int | 100 | percent, 0 to 100 | Music volume. |
| `text_speed` | int | 2 | index 0 to 4 | Message box text speed factor 0.5, 0.75, 1.0, 1.5, 2.0. Not range-checked when read; values outside 0 to 4 index past the table. |
| `rumble` | bool | true | | Controller rumble for player feedback. |
| `pause_mode` | int | 0 | 0 = automatic, 1 = manual | 0 pauses the game when the window loses focus, 1 does not. |
| `language` | string | `"en"` | locale id, e.g. `"en"`, `"it"`, `"ja"` | Language loaded at startup. |
| `render_target_profile` | string | `"full"` (`"reduced"` on the Switch) | `"full"` or `"reduced"` | `"reduced"` renders the lighting, normal and atmosphere passes at half size. Any other value means `"full"`. |
| `preserve_pixel_precision` | bool | false | | Scale the view onto the window by a whole number only, with bars around it. |
| `preserve_aspect_ratio` | bool | false | | Scale both axes by the same factor instead of stretching, with bars on one axis. |
| `splash_screen` | bool | true | | Show the splash screen at start-up; `false` skips it, e.g. while working on levels. |

## Shipped values

| Key | game.json | game_release.json |
|---|---|---|
| `audio_volume_master` | 5 | 50 |
| `audio_volume_music` | 100 | 50 |
| `audio_volume_sfx` | 100 | 50 |
| `fullscreen` | false | true |
| `windowed_width` | 1280 | 1920 |
| `windowed_height` | 720 | 1080 |
| `view_width` | 640 | 480 |
| `view_height` | 360 | 270 |
| `brightness` | 0.5 | 0.5 |
| `vsync` | true | true |
| `text_speed` | 2 | 2 |
| `rumble` | true | true |
| `pause_mode` | 1 | 1 |
| `language` | missing | missing |
| `render_target_profile` | missing | missing |
| `preserve_pixel_precision` | missing | missing |
| `preserve_aspect_ratio` | missing | missing |
| `splash_screen` | true | true |

## Example

```json
{
    "GameConfiguration": {
        "windowed_width": 1280,
        "windowed_height": 720,
        "view_width": 640,
        "view_height": 360,
        "fullscreen": false,
        "brightness": 0.5,
        "vsync": true,
        "audio_volume_master": 100,
        "audio_volume_sfx": 100,
        "audio_volume_music": 100,
        "text_speed": 2,
        "rumble": true,
        "pause_mode": 0,
        "language": "en",
        "render_target_profile": "full",
        "preserve_pixel_precision": false,
        "preserve_aspect_ratio": false,
        "splash_screen": true
    }
}
```

## Keys not in sync

- `game_release.json` is unused. No source file, build script or CMake list refers to it; only
  `game.json` is listed in `CMakeLists.txt`. No build flag selects it.
- `language`, `render_target_profile`, `preserve_pixel_precision` and `preserve_aspect_ratio` are read
  and written by the game but missing from both shipped files. They fall back to their defaults.
- `fullscreen` and `audio_volume_master` in `data/config/game.json` are overwritten on the first run,
  so the shipped values (windowed, master volume 5) never reach the player.
- `pause_mode` ships as 1 (manual) while the code default is 0 (automatic).
