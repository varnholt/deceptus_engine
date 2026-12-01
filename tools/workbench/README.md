# Workbench

The engine's asset tools in one program. Every tool is a plugin with a tab in the workbench
window, and most also run without a window so batch files can use them.

| Plugin | Command | What it does |
|-|-|-|
| ambient occlusion | `generate_ao` | Turns a rasterized level layer into the shadow texture of the ambient occlusion layer, with a live preview while the amount and softness are tuned |
| texture packer | `packtexture` | Strips empty blocks from a texture, folds identical blocks together and writes an atlas plus uv file |
| flow field | `flowfield` | Generates the flow field textures that steer the dust particles (`data/effects/flowfield_vortex.png` is the default spiral) |
| level selector | | Writes `data/config/levels.json` and puts levels into save slots; start the workbench from the game directory |

## Running it

```bat
workbench.exe                                   :: opens the window
workbench.exe generate_ao level.png             :: writes level_ao.png
workbench.exe packtexture --input=level_ao.png --size=64
workbench.exe <command> --help                  :: a plugin's arguments
```

`workbench.exe` in this directory is the prebuilt Windows executable. It is linked statically
and needs no other files.

## Building it

The workbench is a CMake project of its own; it fetches SFML and uses the engine's copy of
imgui from `thirdparty/imgui`.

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

Shared building blocks live in `core/`: a png file picker, preview textures that cope with
images larger than the GPU accepts, and the command line reader.
