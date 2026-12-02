# achievements.json and treasures.json

These two files give achievements and treasures a display name and a description. What the player has
earned or collected is not stored here but in the save file, as a list of identifiers; these files only
map an identifier to its text. Both are designer data, edited by hand, and share the same format.

Read by: `AchievementDefinitions::loadDefinitions` in `src/game/player/achievements.cpp` and
`TreasureDefinitions::loadDefinitions` in `src/game/player/treasures.cpp`, both called from the
`PlayerInfo` constructor in `src/game/player/playerinfo.cpp`. Treasure texts are shown by
`InGameMenuArchives::drawTreasures` in `src/game/ingamemenu/ingamemenuarchives.cpp`.

## Entries

The root is an array of objects.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`id`|string|required|any name|Identifier that scripts and level objects use. If two entries share an id, the later one wins.|
|`name`|string|required|English text|Display name, passed through `tr()` so it can be translated.|
|`description`|string|required|English text|Description, passed through `tr()`.|

All keys are read with `json::at`. A missing key or a wrong type is caught and logged as `failed to parse
... definitions`; entries before the faulty one stay defined, the rest are missing. A missing file logs a
warning and leaves the list empty. The files are read once per run.

## Achievements

Achievements are earned and checked from Lua level scripts with `addAchievement(id)` and
`hasAchievement(id)`; the earned ids are saved with the player (`achievements.earned` in the save file).
The id passed to `addAchievement` does not have to appear in `achievements.json`.

Nothing reads the loaded achievement definitions yet: no menu shows an achievement's name or
description. The Achievements screen of the main menu and the Achievements tab of the in-game Archives
menu show only their static artwork. No level script currently calls `addAchievement`.

## Treasures

A treasure is collected in one of two ways:

- An `Extra` object in a level's `extras` layer with the property `is_treasure` set to `true`. On pickup
  the extra's object name (the `name` in Tiled) is added as the treasure id, instead of going into the
  inventory. See [Extras](../level_design/mechanisms.md#extras) for the extra's other properties.
- A Lua level script calls `addTreasure(id)`; `hasTreasure(id)` checks for it.

The collected ids are saved with the player (`treasures.collected` in the save file), in pickup order.

The Treasures tab of the in-game Archives menu lists every collected treasure with:

- an animation looked up by the treasure id in `data/sprites/extra_animations.json`,
- the `name` from `treasures.json`, or the raw id when the id has no entry,
- the `description` from `treasures.json`, or nothing when the id has no entry.

So a treasure id has to match three things: the extra's object name in the level, an `id` in
`treasures.json`, and an animation name in `extra_animations.json`. A missing text entry only shows the
raw id. A missing animation is logged (`animation '<id>' is not defined in json`) and then dereferences an
empty animation definition, which crashes when the Archives menu is opened.

## Example

```json
[
  {
    "id": "diamond",
    "name": "Nice Diamond",
    "description": "A very beautiful diamond... hey there's a tiny engraving on it."
  }
]
```

## Keys not in sync

- `achievements.json`: the `diamond` entry is loaded but never shown, see [Achievements](#achievements).
- `treasures.json` has only `diamond`. `data/level-catacombs/catacombs.tmx` has two treasure extras,
  `diamond` and `diamond_02`. Picking up `diamond_02` stores the id `diamond_02`, which has no entry in
  `treasures.json` and no animation in `extra_animations.json`.
