# tweaks.json

`data/config/tweaks.json` holds small gameplay tuning values: the controller stick thresholds for
bending down and for camera panning, and how the camera pan ("look around") moves. It is designer
data, edited by hand; the game does not write it.

Read by: `Tweaks::deserialize` in `src/game/config/tweaks.cpp` (loaded once, on first access).
Values are used in `PlayerControls` in `src/game/player/playercontrols.cpp` and `CameraPanorama` in
`src/game/camera/camerapanorama.cpp`.

Every key is optional and falls back to its default. A missing file, invalid json or a missing
`Tweaks` section leaves all defaults in place (a parse error is printed to stderr).

The thresholds and tolerances are compared with controller stick axes normalized to -1..1
(raw SDL axis value / 32767), so they only affect controller input.

## Tweaks

| Key | Type | Default | Unit / range | Effect |
|-|-|-|-|-|
| `bend_down_threshold` | float | 0.6 | stick axis, 0 to 1 | The left stick's vertical axis must exceed this (absolute value) for the player to bend down. The d-pad counts as full deflection. |
| `cpan_tolerance_x` | float | 0.2 | stick axis, 0 to below 1 | Dead zone of the right stick's horizontal axis for camera panning. Beyond it the pan speed scales from 0 at the tolerance to 1 at full deflection. `1` would divide by zero. |
| `cpan_tolerance_y` | float | 0.2 | stick axis, 0 to below 1 | Same for the right stick's vertical axis. |
| `cpan_max_distance_px` | float | 100.0 | px | Longest distance the camera pans away from the player. Ignored while the in-game menu is shown or when `cpan_unlimited` is on. |
| `cpan_look_speed_x` | float | 4.0 | px per update at full deflection | Horizontal pan speed. With the keyboard the full value is used. |
| `cpan_look_speed_y` | float | 3.0 | px per update at full deflection | Vertical pan speed. |
| `cpan_snap_back_factor` | float | 0.85 | ratio per update, 0 to below 1 | When panning ends, or the player is in the air, the pan offset is multiplied by this each update; smaller values snap back faster. `1` or more never returns. |
| `cpan_unlimited` | bool | false | | Removes the distance limit and the room limits from camera panning. Also set by the `cpanlimitoff` console command. |
| `enter_portal_threshold` | float | -0.6 | stick axis | Not used by any code (see below). |
| `player_stencil_alpha` | uint8 | 40 | 0 to 255 | Not used by any code (see below). |

## Example

```json
{
    "Tweaks": {
        "bend_down_threshold": 0.6,
        "cpan_tolerance_x": 0.2,
        "cpan_tolerance_y": 0.2,
        "cpan_max_distance_px": 100.0,
        "cpan_look_speed_x": 4.0,
        "cpan_look_speed_y": 3.0,
        "cpan_snap_back_factor": 0.85
    }
}
```

## Keys not in sync

- `enter_portal_threshold` is in the shipped file and parsed into `Tweaks`, but nothing reads the
  value: entering a portal does not use it. It is unused.
- `player_stencil_alpha` is parsed but nothing reads it, and the shipped file does not contain it.
- `cpan_unlimited` is read but missing from the shipped file (the default `false` applies).
