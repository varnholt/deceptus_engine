# Waterfall testbed

Shows the waterfalls of the catacombs in their rooms, with the level's own artwork, and lets you
change the shader while it runs. Several shaders can be compared side by side.

## Build and start

From a developer command prompt, in this folder:

    cmake -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    build\waterfall_testbed.exe

## Use

- Left: one picture per shader. Drag to move, use the mouse wheel to zoom. The zoom is always a
  whole number, so an uneven pixel comes from the shader and not from the testbed. The game shows
  the level at 3x on a full HD display.
- "Top animation" above each picture: on, the level's animated tiles cover the top of the water as
  in the game. Off, they are left out and the shader's water starts at the pipe.
- Right: the editor. Every change is compiled at once. If it does not compile, the message appears
  below the text and the last working version stays in the picture.
- Lines such as `const float gravity = 220.0;  // 1 .. 800 explanation` appear as sliders.
- Files changed by another program are picked up within a moment.

`waterfall` is the shader the game uses, `data/shaders/waterfall.frag`; saving it changes the game.
The others are in `shaders`:

| Shader | What it is |
|-|-|
| `waterfall_dstar` | dstar's proposal |
| `waterfall_foam` | dstar's look with straight pixels, on the pixel grid of the artwork |

Lights, parallax layers and the faint water in front of the walls are not drawn.

## Render to files

Writes one PNG per frame with the shaders side by side, without opening a window:

    build\waterfall_testbed.exe data/shaders/waterfall.frag lab/waterfall_testbed/shaders/waterfall_foam.frag --waterfall=1579 --frames=60 --output=out

Shader paths are relative to the repository. Further options: `--zoom`, `--width`, `--height`
(level pixels), `--fps`, `--time` (seconds the first frame is drawn at) and
`--gradient=off`.
