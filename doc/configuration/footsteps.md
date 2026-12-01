# footsteps.json

`data/config/footsteps.json` lists the walkable surfaces and the footstep samples played on each of
them. Which surface the player stands on is decided by the level, see [How a surface is chosen](#how-a-surface-is-chosen).
The file is designer data, edited by hand. It is read once, when the player's sounds are loaded; all
samples it names are loaded at the same time.

Read by: `FootstepSurfaces::loadDefinitions` in `src/game/audio/footstepsurfaces.cpp` (called from
`PlayerAudio` in `src/game/player/playeraudio.cpp`); used by `PlayerFootsteps::update` in
`src/game/player/playerfootsteps.cpp` and `Level::getFootstepSurface` in `src/game/level/level.cpp`.

## Root

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`default_surface`|string|required|a `surface` name below|Surface used where neither a footstep surface rectangle nor the level names one.|
|`surfaces`|array|required|-|One entry per surface.|

## surfaces entries

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`surface`|string|required|any name|Identifier the level data refers to. If two entries use the same name, the later one wins.|
|`volume`|float|required|0-1 makes sense|Sample volume, multiplied with the master and sound effects volume settings.|
|`left`|array of strings|required|file names in `data/sounds/`|Samples for the left foot. An empty list makes that foot silent.|
|`right`|array of strings|required|file names in `data/sounds/`|Samples for the right foot.|

Sample names are file names relative to `data/sounds/`, e.g. `player_footstep_grass_l_0.ogg`. A sample
that cannot be found is logged as an error when loading and again when it should play; the step is then
silent.

Every required key is read with `json::at`. A missing key or a wrong type is caught, logged as
`failed to parse footstep definitions` and loading stops there: surfaces before the faulty entry stay
defined, the rest are missing. If the file is missing, a warning is logged, the default surface is
`stone` and no surface has samples, so footsteps are silent.

## How a surface is chosen

The surface is looked up at the player's feet (the bottom centre of the player's rectangle), in this
order:

1. The first enabled `FootstepSurface` object in the level's `footstep_surfaces` layer whose rectangle
   contains that point; its `surface` property names the surface.
2. The `footstep_surface` key in the level's `level.json`, if it is not empty.
3. `default_surface` from this file.

A surface name that is not defined in `surfaces` plays nothing.

## When a step plays

- Only while the player is on the ground, not in water, and moving faster than 0.1 m/s horizontally.
- The time to the next step is `1 / speed` seconds, with the speed (m/s) raised to at least 3, so steps
  are at most a third of a second apart.
- Feet alternate: steps alternate between `right` and `left`.
- Each step picks one sample of that foot's list at random (`std::rand`), so a list of one sample always
  plays the same file. Two steps in a row may pick the same sample.

## Example

```json
{
  "default_surface": "stone",
  "surfaces": [
    { "surface": "stone", "volume": 0.5,
      "left": ["player_footstep_stone_l.ogg"], "right": ["player_footstep_stone_r.ogg"] },
    { "surface": "grass", "volume": 0.4,
      "left": ["player_footstep_grass_l_0.ogg", "player_footstep_grass_l_1.ogg", "player_footstep_grass_l_2.ogg"],
      "right": ["player_footstep_grass_r_0.ogg", "player_footstep_grass_r_1.ogg", "player_footstep_grass_r_2.ogg"] }
  ]
}
```
