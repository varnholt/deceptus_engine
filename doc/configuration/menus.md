# menus.json

`data/config/menus.json` sets how long the in-game menu pages take to slide in and out, and places
the controller button icons on the inventory page that are not part of its psd layout. It is
designer data, edited by hand; the game does not write it. The title and options menus do not use
it; their screen changes are described in [menu_transitions.json](../menu_transitions.md).

Read by: `MenuConfig::MenuConfig` in `src/game/ingamemenu/menuconfig.cpp`, constructed by
`InGameMenuInventory`, `InGameMenuMap` and `InGameMenuArchives` (`src/game/ingamemenu/`). The file is
read again each time one of these pages is created.

`duration_show` and `duration_hide` are required: a missing file or invalid json throws from
`json::parse`, and a missing duration key throws when its null value is converted to float. Neither
is caught. The `inventory` section and each of its keys are optional; a missing key, or a value of
the wrong shape (not a number, not an array of two), keeps the default.

## Top level

| Key | Type | Default | Unit / range | Effect |
|-|-|-|-|-|
| `duration_show` | float | none (required) | seconds, > 0 | Length of the slide-in animation of the inventory, map and archives pages. |
| `duration_hide` | float | none (required) | seconds, > 0 | Length of the slide-out animation of the same pages. |
| `inventory` | object | see below | | Positions of the inventory page's button icons. |

## inventory

Positions are in pixels of the menu's layout, before the panel's own slide offset is added. The
icons are placed by their atlas cell, not by their visible pixels: a small icon has its artwork at
cell offset 5, 4 and a large one at 3, 3. Index 0 is slot 1, index 1 is slot 2.

| Key | Type | Default | Unit / range | Effect |
|-|-|-|-|-|
| `slot_badge_x_px` | array of 2 floats | `[65, 113]` | px | x of the small button icons on the slot plates of the left (profile) panel. |
| `slot_badge_y_px` | float | 138 | px | y of both slot badges. |
| `equip_hint_x_px` | array of 2 floats | `[543, 570]` | px | x of the large button icons next to the equip label on the right panel. |
| `equip_hint_y_px` | float | 246 | px | y of both equip hints. |

## Example

```json
{
    "duration_show": 0.5,
    "duration_hide": 1,
    "inventory": {
        "slot_badge_x_px": [65, 113],
        "slot_badge_y_px": 138,
        "equip_hint_x_px": [543, 570],
        "equip_hint_y_px": 246
    }
}
```
