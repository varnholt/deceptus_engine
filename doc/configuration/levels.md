# levels.json

`data/config/levels.json` is the ordered list of the game's levels. Each entry points to a level's
description file (`level.json`). A level is identified everywhere else by its position in this list, so
the order matters. The file is designer data, edited by hand.

Read by: `Levels::readLevelItem` and `Levels::readLevelItems` in `src/game/level/levels.cpp`, used by
`Game::loadLevel` and `Game::nextLevel` in `src/game/game.cpp`, `LevelTransitionHandler` in
`src/game/level/leveltransitionhandler.cpp`, `MenuScreenFileSelect` in `src/menus/menuscreenfileselect.cpp`
and the `level list` / `level load` console commands in `src/game/debug/console.cpp`.

## Entries

The root is an array of objects.

|Key|Type|Default|Unit / range|Effect|
|-|-|-|-|-|
|`levelname`|string|required|path relative to the game folder|The level's description file, e.g. `data/level-intro/level.json`.|

An entry without `levelname`, a wrong type or a json syntax error is logged and leaves the whole list
empty. The list is read on first use and cached for the rest of the run; if it is empty, the next use
reads the file again.

## How the level index maps to the list

The save file stores the current level as `levelindex`, a zero-based index into this list.

- A new game starts with index `0`, so the first entry is the level a new game begins in.
- Loading a level reads the entry at `levelindex`. An index past the end yields an empty level name.
- When a level is finished (a checkpoint named `end`, the Lua function `nextLevel()`, or the development
  hotkey `N`), the index is increased by one. After the last entry it wraps around to `0`.
- A level transition to another level names the target by its description path. The path must be listed
  here exactly as written, otherwise the transition is refused with the error `level transition target
  '...' is not listed in levels.json`. The index of the matching entry is then stored as `levelindex`.
- Choosing a save slot checks that the level at its `levelindex` has a loadable description; otherwise
  the message "The selected level is not available." is shown.
- Demo recordings store a `level_index` into this list as well.
- The console command `level load <index|name>` takes either an index or part of a description path.

Because only the index is stored, reordering, inserting or removing entries moves existing save games
and demo recordings to a different level.

## Example

```json
[
   {"levelname" : "data/level-catacombs/level.json"},
   {"levelname" : "data/level-intro/level.json"},
   {"levelname" : "data/level-graveyard/level.json"}
]
```
