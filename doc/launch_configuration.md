# Launch Configuration

A tool that starts the game can hand it options for that one run through a launch configuration:
a JSON file whose path is in the environment variable `GAME_LAUNCH_CONFIGURATION`. Set the
variable for the game process only. Without it the game starts as usual.

The game only reads the file. It never writes or deletes it.

```json
{
   "start": { "level": "level-catacombs", "checkpoint": 3 },
   "GameConfiguration": { "fullscreen": false, "windowed_width": 1600, "windowed_height": 900 }
}
```

Both objects are optional. The game ignores keys it does not know, so new options can be added
to the file later.

## start

Skips the main menu and loads a level, like continuing a save slot does.

| Key | Meaning |
|-|-|
| `level` | the level: its index in `data/config/levels.json`, or part of its entry there, matched without regard to case. `level-catacombs` finds `data/level-catacombs/level.json`, and the first match wins. The console's `level load` finds levels the same way |
| `checkpoint` | optional: the checkpoint to spawn at. It is stored in the current save slot for that level, so the level spawns the player there as it does after a restart from that checkpoint. Without it the player spawns where the save slot says |

If no level matches, the error goes to the log and the game stays in the main menu. The run plays
in the current save slot (slot 0) as `savestate.json` has it, so checkpoints reached during the run
are saved there as usual.

## GameConfiguration

Uses the same keys as `game.json` in the settings directory, such as `fullscreen`,
`windowed_width`, `windowed_height`, `vsync`, `audio_volume_master` or `language`. The file needs
only the keys it changes. They are applied on top of the player's settings when the game starts
and last for this run only: whenever the game saves its settings, it writes the player's own
values for these keys, so `game.json` never receives them. For the same reason, a change the
player makes to one of these settings during the run is not saved.

## Where settings live

`game.json` and `savestate.json` are read from and written to the settings directory,
`%APPDATA%\deceptus\settings` on Windows (`deceptus-dev` for development builds) and
`~/.local/share/deceptus/settings` on Linux and macOS. The copies in `data/config` are only the
defaults a settings file starts from when it does not exist yet.

The workbench's **Play** page writes a launch configuration and starts the game with it; see
`tools/workbench/README.md`.
