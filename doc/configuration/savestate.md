# savestate.json

`savestate.json` holds the player's save slots: which level they are in, the checkpoint reached per
level, inventory, health, weapons, statistics, achievements, treasures, per-level mechanism state and
script progress flags. The game writes it while playing, so it is player data, not designer data.
`data/config/savestate.json` is only the bundled default that seeds the player's own copy.

Read by: `SaveState::deserializeFromFile` and `SaveState::deserialize` / `from_json(SaveState)` in
`src/game/state/savestate.cpp`, plus the `from_json` functions of the nested types
(`src/game/player/playerinfo.cpp`, `inventory.cpp`, `extratable.cpp`, `health.cpp`, `skill.cpp`,
`playerstats.cpp`, `weaponsystem.cpp`, `achievements.cpp`, `treasures.cpp`,
`src/game/state/progressionstate.h`). `levelstate` entries are read by `Level::loadSaveState` in
`src/game/level/level.cpp`.

## Where the file lives

- The game reads and writes `<settings dir>/savestate.json`, resolved by `GamePaths::getPreferencesFile`
  in `src/framework/tools/gamepaths.cpp` (see [game.json](game.md) for the settings dir per platform).
- When that file does not exist, it is copied from `data/config/savestate.json`. An existing file is
  never overwritten from the bundled one.
- Read when the player restarts at the last checkpoint (`Game::goToLastCheckpoint` in `src/game/game.cpp`), when the main menu continues
  (`src/menus/menuscreenmain.cpp`) and when the file select screen opens (`src/menus/menuscreenfileselect.cpp`).
- Written in full by `SaveState::serializeToFile` when a checkpoint is reached
  (`src/game/mechanisms/checkpoint.cpp`), on a level transition (`src/game/level/leveltransitionhandler.cpp`)
  and when a slot is deleted (`src/menus/menuscreenfileselect.cpp`).
- On player death `SaveState::writePlayerStatsToFile` re-reads the file and replaces only
  `playerinfo.stats` of the current slot (`src/game/player/player.cpp`).
- Every write goes to `savestate.json.tmp` first and replaces the save file only when it is complete.
  The version it replaces is kept as `savestate.json.bak`, unless that version is damaged.
- When the save file cannot be parsed, the backup is loaded instead and the log says so.
- Nothing is written while demo mode is active.

## Structure

The top level is a json array with one object per save slot. The game has three slots; extra entries
are ignored and missing entries leave the slot unchanged. A slot whose `playerinfo.name` is empty
counts as empty in the file select menu.

If any slot fails to parse (missing required key, wrong type), the exception is logged and the backup
is loaded. Without a usable backup, that slot and all later slots are not loaded.

## Slot object

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `levelindex` | int | 0 | index into `levels.json` | Level the slot resumes in. Optional. |
| `checkpoints` | object, string to int | empty | level description filename to checkpoint index | Checkpoint reached per level; a level without an entry starts at its start position. Optional. |
| `playerinfo` | object | empty player (slot counts as empty) | see below | Player data. Optional. |
| `levelstate` | object | null | see below | Saved mechanism state per level. Optional. |
| `progress` | array of strings | empty | progress ids | Script progress flags completed, set and queried from level Lua scripts. Optional; non-string entries are skipped. |

## playerinfo

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `name` | string | | | Slot name shown in the file select menu. Required: `json::at` throws when `playerinfo` exists without it. |
| `inventory` | object | empty | | `items`: array of item names, `slots`: array of exactly two item names assigned to the item buttons. Both optional. |
| `extras` | object | lives 1, health 4, health max 12, skills 0 | | `health` object with `lives`, `health`, `health_max` (ints, all required) and `skills` object with `skills` (int bit mask, required). Both `health` and `skills` are required once `extras` is present. |
| `stats` | object | 0, 0 | counts | `death_count_overall` and `death_count_current_level`, both optional. |
| `weapons` | object | no weapons | | `weapons`: array of weapon names (`bow`, `gun`, `sword`, `harpoon`; unknown names are skipped), `selected`: name of the selected weapon. Both optional. |
| `achievements` | object | none | | `earned`: array of achievement ids from `achievements.json`. Optional. |
| `treasures` | object | none | | `collected`: array of treasure ids from `treasures.json`. Optional. |

## levelstate

An object keyed by level description filename. Each value is written by `Level::saveState` and holds:

| Key | Type | Effect |
|---|---|---|
| mechanism type key | object | State of the mechanisms of that type, as written by each mechanism's `serializeState`. |
| `__visited_rooms` | array of strings | Sub-room keys the player has visited; revealed on the in-game map. |
| `__map_revealed` | bool | Whether the whole level map is revealed. |

A level without an entry, or with a null entry, starts with its mechanisms in their level-file state.

## Example

```json
[
    {
        "levelindex": 0,
        "checkpoints": { "data/level-catacombs/catacombs.json": 2 },
        "playerinfo": {
            "name": "catacombs",
            "inventory": { "items": ["key_crypt"], "slots": ["key_crypt", ""] },
            "extras": {
                "health": { "lives": 1, "health": 4, "health_max": 12 },
                "skills": { "skills": 0 }
            },
            "stats": { "death_count_overall": 3, "death_count_current_level": 1 },
            "weapons": { "weapons": ["sword"], "selected": "sword" },
            "achievements": { "earned": [] },
            "treasures": { "collected": [] }
        },
        "levelstate": {},
        "progress": []
    }
]
```

Item, checkpoint and file names in the example are placeholders.

## Keys not in sync

- `checkpoint` (singular) in the shipped file is unused. The reader uses `checkpoints`, an object per level.
- The shipped file only has `levelindex`, `checkpoint` and `playerinfo.name`. All other keys above
  are missing and fall back to their defaults.
- The shipped slot has `name` set to `"catacombs"`, so on a first run the copied file already shows
  slot 1 as an existing save starting in level 0, not an empty slot.
