# Workbench

The engine's asset tools in one program. Every tool is a plugin with a tab in the workbench
window, and most also run without a window so batch files can use them.

| Plugin | Command | What it does |
|-|-|-|
| ambient occlusion | `generate_ao` | Turns a rasterized level layer into the shadow texture of the ambient occlusion layer, with a live preview while the amount and softness are tuned |
| texture packer | `packtexture` | Strips empty blocks from a texture, folds identical blocks together and writes an atlas plus uv file |
| flow field | `flowfield` | Generates the flow field textures that steer the dust particles (`data/effects/flowfield_vortex.png` is the default spiral) |
| level selector | | Writes `data/config/levels.json` and puts levels into save slots; start the workbench from the game directory |
| animation editor | | Plays the sprite animations of an animation json file (e.g. `data/sprites/animations.json`) and edits their frame size, offset, origin, texture and frame durations; start the workbench from the game directory |
| cutscene editor | | Edits the cutscene json files described in `data/scripts/cutscene.md`, with a timeline of the time-based entries |
| eye positions | `eye_positions` | Finds the player's eye in every frame of `data/sprites/player.png` and writes `data/sprites/eye_positions.json`, which the head torch is placed from; the tab shows every cycle frame by frame with the helmet on it |

## Running it

```bat
workbench.exe                                   :: opens the window
workbench.exe generate_ao level.png             :: writes level_ao.png
workbench.exe packtexture --input=level_ao.png --size=64
workbench.exe eye_positions --write             :: run from the game directory
workbench.exe <command> --help                  :: a plugin's arguments
```

`workbench.exe` in this directory is the prebuilt Windows executable. It is linked statically
and needs no other files.

## Eye positions

Rerun it whenever the player sprite sheet or `animations.json` changes. The eye is found
structurally rather than by an exact colour: a dark pixel two pixels tall, next to skin, with an
identically coloured partner two or three pixels to the side. The sheet was authored in blocks
whose palettes drifted, so the colour is matched with a tolerance. Frames without a visible eye
(blinks) are interpolated from their neighbours, and the cycles the game builds by reversing
another one (`player_bend_up_*`, `player_dash_stop_*`) get their source's positions reversed.

Player cycles that get no entry, and why that is correct:

| cycle | reason |
|-|-|
| `player_death*` | the head torch is switched off while the player is dead |
| `player_jump_{init,up,midair,down}_attack_sword_legs_*` | legs only art, the head comes from the auxiliary cycle |
| `player_jump_dust*`, `player_wallslide_dust`, `player_water_splash` | effects, never the player cycle |
| `player_bend_down_attack_sword_2_r`, `player_standing_attack_sword_3_r` | no art in that region of the sheet |

`lab/headtorch_helmet_offset` drives the running game to check the helmet in place.

## Building it

The workbench is a CMake project of its own; it fetches SFML and uses the engine's copy of
imgui from `thirdparty/imgui` and of nlohmann json from `thirdparty/json`.

```bat
cmake -S tools/workbench -B build_workbench -A x64
cmake --build build_workbench --config Release
copy build_workbench\Release\workbench.exe tools\workbench\
```

## Adding a plugin

1. Create a directory under `plugins/` with a class deriving from `WorkbenchPlugin`
   (`core/workbenchplugin.h`). `commandName()` is the command line name, `title()` the tab
   label, `drawUi()` draws the tab's contents.
2. Override `runCommandLine()` and `printUsage()` if the tool should also run without a window.
3. Add it to `createPlugins()` in `plugins/plugins.cpp` and its sources to `CMakeLists.txt`.

Shared building blocks live in `core/`: a file picker, preview textures that cope with
images larger than the GPU accepts, and the command line reader.
