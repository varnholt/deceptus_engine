# Head torch helmet offset

In game checks for the head torch helmet: drive the game through the player's animation cycles
and capture where the helmet and beam actually land.

The eye position data the helmet is placed from, `data/sprites/eye_positions.json`, is generated
and reviewed frame by frame in Deceptus Workbench (`tools/workbench`, page **Eye Positions**,
or `workbench eye_positions --write` from the game directory). That page also shows the helmet on
every frame, which is what the offline contact sheets of this folder used to do.

## drive_helmet_check.py

Runs the desktop build with the head torch and the sword equipped, walks a few animation cycles and
saves an upscaled crop strip per cycle to `out/`.

```
uv run --with pywin32 --with pillow python drive_helmet_check.py build_rel
uv run --with pywin32 --with pillow python drive_helmet_check.py build_rel --only 01_run --full-frames
```

It sweeps every cycle reachable from flat ground in both directions, once with the sword and once
without. `--only <substring>` narrows it to one capture, `--full-frames` saves the whole window
rather than a crop - worth reaching for before believing something is missing, since the crop
happily cuts the beam off when the player runs out of it.

Notes, each of which cost a run:

- `PrintWindow` returns black frames while the game is fullscreen, so the run flips
  `%APPDATA%\deceptus\settings\game.json` to windowed and restores it afterwards.
- A fresh save state starts in the intro level even with `levelindex: 0`, so the catacombs are loaded
  from the console.
- The save state already fills both inventory slots. They have to be cleared before the head torch
  and the sword go in, otherwise the sword never reaches a slot and the attack button does nothing.
- Console commands are typed as real key events. If the console is not actually open the letters hit
  the global hotkeys - `m` in "item" starts the frame recorder and floods the repo root with bmp
  dumps, `s` in "sword" writes the whole render target set there. The run deletes both on the way
  out. `n` loads the next level and `r` resets, so a badly timed one can also derail the run.
- The camera does not centre the player at checkpoint 1, hence `CROP_CENTER_OFFSET_X/Y`.

## review_strips.py

Crops the strips `drive_helmet_check.py` saved to `out/` down to the head by locating the lamp, and
stacks them into one image so all cycles can be reviewed side by side.

```
uv run --with numpy --with pillow python review_strips.py --out heads.png
```

The level has its own yellow green markers and candle flames, so it takes the blob nearest the middle
of the crop - it still picks a candle when the player has walked out of frame.
