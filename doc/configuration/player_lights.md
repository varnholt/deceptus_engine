# Player lights

Two files describe the light the player carries. `player_light.json` is the soft glow that always
surrounds the player; `player_headtorch.json` is the beam of the head torch item, one light per facing
direction plus the effects that animate it. Both are designer data, edited by hand.

Read by:
- `player_light.json`: `Level::Level` in `src/game/level/level.cpp`, through `LightSystem::createLightInstance` and `LightSystem::LightInstance::deserialize` in `src/game/effects/lightsystem.cpp`
- `player_headtorch.json`: `ItemHeadTorch::onEquipped` in `src/game/items/itemheadtorch.cpp`; `left` and `right` also go through `LightSystem::LightInstance::deserialize`

## Light keys

Both files describe a light with the same set of keys, read by `LightSystem::LightInstance::deserialize`.
Every key is optional; a missing key keeps the default. If the light's json is not an object at all, it
is ignored and the light keeps all defaults.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`texture`|string|`data/light/smooth.png`|path relative to the game folder|Light texture. Unlike the `texture` property of a light in Tiled, this is the full path, not a file name inside `data/light`.|
|`color_r`, `color_g`, `color_b`|int|`255`|0-255 (cast to 8 bit, larger values wrap)|Light colour.|
|`color_a`|int|`80`|0-255|Light intensity; `0` is invisible.|
|`width_px`, `height_px`|int|`256`|pixels|Size the texture is stretched to.|
|`center_offset_x_px`, `center_offset_y_px`|int|`0`|pixels|Offset from the centre of the light quad to the point the light is cast from. Shadows are extruded from that point.|
|`enabled`|bool|`true`|-|Whether the light is drawn. The head torch overrides it, see below.|

## player_light.json

The glow is created with every level and follows the centre of the player's body. Its alpha is set to
`0` while the player is dead. The developer console commands `playerlight enable`, `playerlight disable`
and `playerlight alpha <0-255>` change it at run time.

The root object holds the [light keys](#light-keys) directly. A missing file throws a json parse error
from the level constructor.

```json
{
    "enabled": true,
    "texture": "data/light/smooth.png",
    "color_r": 255, "color_g": 255, "color_b": 255,
    "color_a": 10,
    "width_px": 256,
    "height_px": 256
}
```

## player_headtorch.json

The file is read each time the head torch is equipped. Only the light for the current facing direction
is drawn; the other one is switched off. The beam is placed at the player's eye in the current animation
frame, so it follows the head through every animation.

A missing file throws a json parse error. The sections `left`, `right`, `dust`, `flicker`, `jitter`,
`landing_tilt` and `dust_burst` are read with `operator[]` on a const json object, so each of them must be
present: a missing section is undefined behaviour (an assertion in debug builds). Keys inside a section
are optional. `fade_in` is the only optional section.

### left, right

The [light keys](#light-keys), plus the beam position. `enabled` has no effect here, the head torch
switches the lights itself.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`offset_x_px`|float|left `-163.2`, right `91.2`|pixels|Horizontal offset from the eye to the centre of the beam quad.|
|`offset_y_px`|float|`-48`|pixels|Vertical offset from the eye to the centre of the beam quad.|
|`center_offset_x_px`|int|`0`|pixels|Where the lamp sits relative to the quad centre; for a 256 px wide beam, `128` (left) and `-128` (right) put it at the quad's inner edge. The shadow origin's x is clamped to within 0.12 m (about 6 px) of the player's body centre, so the beam never casts shadows from inside a box the player is pushing.|

The beam is rotated around the lamp end, the texture's vertical middle on the side facing the player.
The offsets were tuned against the 72x48 animation frames with their origin at (36, 48); wider cycles
are corrected for automatically.

The beam's full brightness is the `left` light's `color_a`. It is applied to whichever beam is active,
so `color_a` in `right` has no effect.

### dust

Drifting dust motes drawn inside the beam by the shader `data/shaders/light_noise.frag`. Each layer is
noise sampled in world pixels, so the motes stay put while the player moves.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`enabled`|bool|`false`|-|Loads the dust shader. Without it neither dust nor `flicker` is drawn.|
|`intensity`|float|`1.0`|multiplier, 0 = no dust|Brightness of the motes.|
|`layer_1_size`|float|`6.0`|world pixels, > 0|Noise cell size of the first layer; larger values give larger, fewer motes.|
|`layer_1_speed_x`, `layer_1_speed_y`|float|`3.0`, `-2.0`|world pixels per second|Drift of the first layer.|
|`layer_2_size`|float|`4.0`|world pixels, > 0|Noise cell size of the second, fainter layer.|
|`layer_2_speed_x`, `layer_2_speed_y`|float|`-2.0`, `3.5`|world pixels per second|Drift of the second layer.|

### flicker

Dims the whole beam by a slowly changing noise value. Only active when `dust.enabled` is `true`.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`speed`|float|`3.0`|noise steps per second|How fast the brightness changes.|
|`amount`|float|`0.12`|0-1|Largest fraction of the brightness taken away; `0` disables the flicker.|

### jitter

After a hard landing the beam shakes on two sine waves that decay to zero.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`duration_s`|float|`0.4`|seconds, > 0|Length of the shake.|
|`magnitude_m`|float|`0.12`|box2d metres (1 m = 48 px)|Largest displacement, at the start of the shake.|

### landing_tilt

On every landing the beam tilts downwards and eases back.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`duration_s`|float|`0.8`|seconds, > 0|Time to ease back to level.|
|`max_degrees`|float|`6.0`|degrees|Tilt at the moment of landing.|

### dust_burst

After a hard landing the dust intensity is raised and falls back to `dust.intensity`.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`duration_s`|float|`0.5`|seconds, > 0|Length of the burst.|
|`peak_multiplier`|float|`4.0`|multiplier, >= 1|Dust intensity factor at the start of the burst.|

### fade_in

Optional. When the player appears (the head animation becomes visible) the beam and the helmet fade in.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`duration_s`|float|`0.5`|seconds, > 0|Length of the fade-in.|

### Example

```json
{
    "left": {
        "texture": "data/light/spotlight_l.png",
        "color_r": 255, "color_g": 200, "color_b": 100, "color_a": 255,
        "width_px": 256, "height_px": 128,
        "center_offset_x_px": 128, "center_offset_y_px": 0,
        "offset_x_px": -163, "offset_y_px": -48
    },
    "right": { "...": "same keys, mirrored" },
    "dust": { "enabled": true, "intensity": 1.0, "layer_1_size": 3.0, "layer_1_speed_x": 3.0, "layer_1_speed_y": -2.0,
              "layer_2_size": 2.0, "layer_2_speed_x": -2.0, "layer_2_speed_y": 3.5 },
    "flicker": { "speed": 3.0, "amount": 0.3 },
    "jitter": { "duration_s": 0.4, "magnitude_m": 0.35 },
    "landing_tilt": { "duration_s": 0.8, "max_degrees": 7.0 },
    "dust_burst": { "duration_s": 0.5, "peak_multiplier": 4.0 }
}
```

## Keys not in sync

- `player_headtorch.json` has no `fade_in` section; the fade-in uses the 0.5 s default.
- `right.color_a` is effectively unused, see [left, right](#left-right).
