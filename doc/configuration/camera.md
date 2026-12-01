# camera.json

`data/config/camera.json` tunes how the camera follows the player: horizontal easing and lead, the
focus zone the player may move in before the camera moves, and the panic lines that make the camera
catch up vertically. It is designer data. It can be edited by hand or with the camera system window
of the development build (`F3`, see [development hotkeys](../development_hotkeys.md)), whose
**File > Save Configuration** writes all values back to `data/config/camera.json` relative to the
working directory, and **Reload Configuration** reads them again.

Read by: `CameraSystemConfiguration::deserialize` in `src/game/camera/camerasystemconfiguration.cpp`
(loaded once, on first access). Values are used in `CameraSystem::updateX`, `CameraSystem::updateY`,
`CameraSystem::syncNow`, `CameraSystem::getY` in `src/game/camera/camerasystem.cpp`,
`CameraRoomLock` in `src/game/camera/cameraroomlock.cpp` and `BoomEffect` in
`src/game/effects/boomeffect.cpp`.

All keys except `camera_shaking_enabled` are required. A missing file or invalid json throws from
`json::parse` and is not caught, so the game stops at startup. A missing required key is not handled
either: the section is read through a const json object, so `operator[]` asserts in debug builds and
is undefined in release builds, and `get` on the resulting null throws.

## CameraSystemConfiguration

| Key | Type | Default | Unit / range | Effect |
|-|-|-|-|-|
| `velocity_factor_x` | float | 4.0 (required) | per second, > 0 | Horizontal follow rate. Each frame the camera moves `distance to target * dt * factor`, so higher values ease in faster. The same rate drives the focus zone shift and how fast the lead catches up with the player's speed. `0` or less switches the lead off. |
| `lead_factor_x` | float | 0.8 (required) | ratio, 0 to 1 | How far ahead of a running player the camera aims, as a fraction of the follow's own time constant (`lead = player speed * lead_factor_x / velocity_factor_x`). `0` aims at the player, `1` cancels the easing and glues the camera to the player. |
| `focus_zone_divider` | float | 6.0 (required) | divisor, > 0 | Half width of the horizontal focus zone is `view width / divider` px. The camera only starts following once the aim point leaves this zone. Larger values give a smaller zone. |
| `target_shift_factor` | float | 0.75 (required) | ratio of the focus half width | With `follow_player_orientation`, the focus zone is shifted by `half width * factor` towards the side the player is facing away from, so more of the view lies ahead. |
| `back_in_bounds_tolerance_x` | int | 10 (required) | px | Once triggered, the camera keeps following horizontally until the aim point is within this distance of the focus zone centre. |
| `follow_player_orientation` | bool | false (required) | | Enables the focus zone shift by facing direction (`target_shift_factor`). |
| `velocity_factor_y` | float | 3.0 (required) | per second, > 0 | Vertical follow rate, applied like `velocity_factor_x`. Outside panic mode it is ramped up over the first second with an ease-out curve. |
| `panic_line_divider` | float | 2.5 (required) | divisor, > 0 | The upper and lower panic lines lie `view height / divider` px above and below the view centre. When the player crosses one, the camera enters panic mode and keeps following until the player is back on the ground. |
| `panic_acceleration_factor_y` | float | 2.0 (required) | multiplier | Replaces the ease-out ramp of the vertical follow speed while in panic mode. |
| `view_ratio_y` | float | 1.5 (required) | divisor, > 1 | Vertical anchor: the view's top edge is `camera y - view height / ratio`, so with 1.5 the tracked point sits two thirds down the view. Also sets the top and bottom margins the room lock keeps. |
| `back_in_bounds_tolerance_y` | int | 10 (required) | px | Vertical equivalent of `back_in_bounds_tolerance_x`: the vertical follow stops once the player is this close to the view centre. |
| `player_offset_y` | int | 0 (required) | px, positive is down | Added to the player's y position before tracking, both while following and when the camera snaps to the player. |
| `camera_shaking_enabled` | bool | true (optional) | | When `false`, explosions (`BoomEffect`) do not shake the screen. |

## Example

```json
{
    "CameraSystemConfiguration": {
        "velocity_factor_x": 4.0,
        "lead_factor_x": 0.8,
        "focus_zone_divider": 100.0,
        "target_shift_factor": 0.5,
        "back_in_bounds_tolerance_x": 10,
        "follow_player_orientation": false,
        "velocity_factor_y": 3.0,
        "panic_line_divider": 2.5,
        "panic_acceleration_factor_y": 2.0,
        "view_ratio_y": 1.5,
        "back_in_bounds_tolerance_y": 10,
        "player_offset_y": 12
    }
}
```

## Keys not in sync

- `camera_shaking_enabled` is read (optional) but missing from the shipped file. Saving from the
  camera window adds it.
- The shipped values differ from the code's member defaults for `focus_zone_divider` (100 vs 6),
  `target_shift_factor` (0.5 vs 0.75) and `player_offset_y` (12 vs 0). Since all three keys are
  required, the member defaults only matter before the file is loaded.
