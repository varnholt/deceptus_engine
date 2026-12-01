# controls.json

`controls.json` binds the game's actions to keyboard keys and controller buttons. The file in
`data/config/` is only the bundled default: the game reads and writes a copy in the per-user
settings directory (`GamePaths::getPreferencesFile`), which is seeded from `data/config/controls.json`
the first time it is needed. It is a player setting, written by the game when the player rebinds in
the controls menu.

Read by: `InputConfiguration::deserialize` and `InputConfiguration::deserializeControllerSection` in
`src/game/config/inputconfiguration.cpp`. Loaded by `InputConfiguration::getInstance` (keyboard file)
and `GameControllerIntegration` in `src/game/controller/gamecontrollerintegration.cpp` (per-controller
file). Written by `MenuScreenControls` in `src/menus/menuscreencontrols.cpp`.

## Files

| File (in the settings directory) | Content | Read | Written |
|-|-|-|-|
| `controls.json` | `keyboard` and `controller` sections | at startup | when the player saves bindings with the keyboard selected in the controls menu; also written with the defaults when the file does not exist |
| `controls_controller_<guid>.json` | `controller` section only | when a controller with that SDL GUID is connected; its bindings are merged over the current ones | when the player saves bindings with that controller selected |

## Loading rules

- The built-in defaults are applied first, then each entry of the file overrides one action. An
  action missing from the file keeps its default binding.
- An unknown action name or an unknown key or button name logs a warning and skips that entry.
- Invalid json, a missing `Controls` section or a non-string value logs an error and resets all
  bindings to the defaults.
- A missing `keyboard` or `controller` section inside `Controls` is not handled: the section is
  looked up through a const json reference, which asserts in debug builds and is undefined in release
  builds. Keep both sections, even if empty (`{}`).
- Two actions on the same key: the key triggers only the action listed last in the file (json keys
  are processed in alphabetical order). This includes a key that is still bound to another action by
  default.

## Controls.keyboard and Controls.controller

Each section maps an action name to a key name (`keyboard`) or a button name (`controller`).

| Action | Type | Default key | Default button | Effect |
|-|-|-|-|-|
| `up` | string | `Up` | `DpadUp` | Up |
| `down` | string | `Down` | `DpadDown` | Down (also bend down) |
| `left` | string | `Left` | `DpadLeft` | Walk left |
| `right` | string | `Right` | `DpadRight` | Walk right |
| `jump` | string | `Space` | `South` | Jump |
| `slot_1` | string | `LControl` | `West` | Use the item in slot 1 |
| `slot_2` | string | `LAlt` | `North` | Use the item in slot 2 |
| `look` | string | `LShift` | none (right stick) | Hold to pan the camera with the direction keys |
| `action` | string | `Enter` | `East` | Action (interact) |
| `inventory` | string | `Tab` | `Back` | Open the inventory |

Analog sticks are not configured here: the left stick always moves, the right stick always pans the
camera (thresholds in [tweaks.json](tweaks.md)).

### Key names

Letters `A` to `Z`; `Num0` to `Num9`; `Numpad0` to `Numpad9`; `F1` to `F12`; `Escape`, `LControl`,
`LShift`, `LAlt`, `LSystem`, `RControl`, `RShift`, `RAlt`, `RSystem`, `Menu`, `LBracket`,
`RBracket`, `Semicolon`, `Comma`, `Period`, `Apostrophe`, `Slash`, `Backslash`, `Grave`, `Equal`,
`Hyphen`, `Space`, `Enter`, `Backspace`, `Tab`, `PageUp`, `PageDown`, `End`, `Home`, `Insert`,
`Delete`, `Add`, `Subtract`, `Multiply`, `Divide`, `Left`, `Right`, `Up`, `Down`, `Pause`.

Names are case sensitive (`getKeyboardNameToKeyMap` in `inputconfiguration.cpp`).

### Button names

`South`, `East`, `West`, `North` (face buttons by position, e.g. A, B, X, Y on an Xbox pad), `Back`,
`Guide`, `Start`, `LeftStick`, `RightStick`, `LeftShoulder`, `RightShoulder`, `DpadUp`, `DpadDown`,
`DpadLeft`, `DpadRight`. Triggers cannot be bound. Names are case sensitive
(`getControllerButtonNameToSdlMap` in `inputconfiguration.cpp`).

## Example

```json
{
    "Controls": {
        "keyboard": {
            "action": "Enter",
            "jump": "Space",
            "left": "Left",
            "right": "Right",
            "up": "Up",
            "down": "Down",
            "look": "LShift",
            "slot_1": "LControl",
            "slot_2": "LAlt"
        },
        "controller": {
            "action": "East",
            "jump": "South",
            "slot_1": "West",
            "slot_2": "North"
        }
    }
}
```

## Keys not in sync

- `inventory` is a valid action but missing from both sections of the shipped file, so it always
  starts on its defaults (`Tab`, `Back`).
- `left` and `right` are missing from the shipped `controller` section; the defaults `DpadLeft` and
  `DpadRight` apply.
