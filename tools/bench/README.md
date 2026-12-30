# Deceptus Bench

The engine's asset tools in one program. Every tool is a plugin with a page in the bench
window, and most also run without a window so batch files can use them.

| Category | Plugin | Command | What it does |
|-|-|-|-|
| Run | Run Setup |  | The window and splash screen choices of a start, and a Build and a Start button for every platform the system builds: its own (Windows, Linux or macOS), the Linux container on Windows, WebAssembly and Switch; the toolbar starts the selected one |
|  | Recording | `make_media` | Records the game into a lossless master while it is played and cuts the README and itch.io media from it: stills, screenshot, thumbnail, MP4 and GIFs within a size budget; Windows only |
| Levels | Level Checks | `check_level` | Finds what a level sync from the artists' repository broke: object names used twice, names the level script resolves that the map lacks, and files the map refers to that do not exist |
|  | Level Patcher | `apply_patch` | Applies an artist's unified diff to the files in `data/level-catacombs`, finding each hunk by its content so the patch still fits after the level changed elsewhere |
|  | Level Selector |  | Writes `data/config/levels.json` and puts levels into save slots |
| Configuration | Configuration |  | Edits every file in `data/config` except `levels.json` and `menu_transitions.json`, and the player's `game.json`, `controls.json` and `savestate.json` in the game's settings folder, checked against `doc/configuration` |
|  | Menu Transitions |  | Edits `data/config/menu_transitions.json`, how one menu screen gives way to the next (see `doc/menu_transitions.md`): the default transition and the rules for pairs of screens, with a plot of the easing curve; a running development build picks up a save at once |
| Art | Rasterize Layer | `rasterize_layer` | Draws one tile layer of a tmx map into a png of exactly the map's size with the map origin at 0, 0; the input of the ambient occlusion tool |
|  | Ambient Occlusion | `generate_ao` | Turns a rasterized level layer into the shadow texture of the ambient occlusion layer, with a live preview while the amount and softness are tuned |
|  | Texture Packer | `packtexture` | Strips empty blocks from a texture, folds identical blocks together and writes an atlas plus uv file |
|  | Normal Maps | `generate_normals` | Writes `<atlas>_normals.png` for tile atlases; every filter stays inside its tile, so detail never bleeds into tiles that are not neighbours in the level |
|  | Flow Field | `flowfield` | Turns a Lua script, `flow(x, y)` returning a direction, into the flow field textures that steer the dust particles; gradient, swirl and spiral are presets to start from, the spiral is `data/effects/flowfield_vortex.png` |
|  | Animation Editor |  | Plays the sprite animations of an animation json file (e.g. `data/sprites/animations.json`) and edits their frame size, offset, origin, texture and frame durations |
|  | Eye Positions | `eye_positions` | Finds the player's eye in every frame of `data/sprites/player.png` and writes `data/sprites/eye_positions.json`, which the head torch is placed from; the page shows every cycle frame by frame with the helmet on it |
|  | Cutscene Editor |  | Edits the cutscene json files described in `data/scripts/cutscene.md`, with a timeline of the time-based entries |
| Audio | Music Converter | `convert_music` | Converts an mp3, wav, flac or ogg file into the Ogg Vorbis music the game plays, by default into `data/music`, optionally normalized to a loudness; normalizes a whole folder of music in place |
|  | Audio Report | `audio_report` | Lists the duration, loudness and sample peak of everything in `data/music` and `data/sounds` and flags music off the loudness target, effects peaking at full scale and effects far quieter than their variants; sets the gain of a selected file |
| Ship | Release | `release` | Deploys the game with its data into the folder it is run from, packages the shipping game into `release/<platform>`, and installs the latest Linux build on a Steam Deck |
|  | Update | `update` | Updates the game directory to the latest Windows build on GitHub, replacing only what `update_list.json` names and keeping a backup of it; Windows only |
| Localization | Translations | `extract_translations` | Translates the strings of `data/locale/<locale>.json` in the manner of Qt Linguist, with per-string checks, and collects new strings from the C++, Lua, TMX and item files like Qt's lupdate |

Plugins that work on game data find the `data` directory from wherever the bench is started,
the game directory, the repository or any directory below them.

## Using it

Start `bench.exe` (`bench` on Linux and macOS) without arguments. The window has four parts:

- **Toolbar**, always at the top: the platform, the level and checkpoint, and **Play** (F5),
  **Stop** (Shift+F5) and **Build** (Ctrl+B) for the selected platform. The game can be started
  from whatever page is open. The status next to the buttons says what runs or how it ended;
  clicking it opens the output.
- **Sidebar**: the pages by group (Run, Levels, Art, Audio, Ship, Localization). The gear at its
  bottom opens the **Settings**, and the three buttons next to it switch between light, dark and
  the system's appearance. The appearance is kept in `appearance.txt` in the settings folder; in
  system mode the bench follows a change of the Windows setting while it runs. Linux and
  macOS are not asked, so there the system's appearance is dark.
- **Page**: the selected page with its name and what it is for. Pages mark their main action,
  such as **Save** or **Pack**, in the accent colour. Buttons that show only an icon name their
  action in a tooltip.
- **Output**, docked below the page: what builds, the running game, deploys, updates and
  recordings write. It follows new lines like `tail -f` until it is scrolled up, colours warnings
  and errors (the game's and the compiler's), counts them in its header and filters by text.
  Closed, its header still shows the newest line; it opens by itself when something fails, and
  its top edge can be dragged.

**Settings** holds the paths the bench needs once: the engine repository the platforms are
built from (the checkout the bench runs in by default), the game executable of the system the
bench runs on, the deploy folder, Tiled and the Switch emulator. They are kept in `play.json`
in the settings folder, except the executable, which follows the last build or deploy.

The settings folder is `%LOCALAPPDATA%\bench` on Windows, `$XDG_CONFIG_HOME/bench` (by
default `~/.config/bench`) on Linux and `~/Library/Application Support/bench` on macOS.
When it does not exist yet, the first start copies the settings folder of the tool's previous
name next to it, if there is one.

## Running it

```bat
bench.exe                                   :: opens the window
bench.exe rasterize_layer --show-layer level level.tmx level.png
bench.exe generate_ao level.png             :: writes level_ao.png
bench.exe packtexture --input=level_ao.png --size=64
bench.exe generate_normals --tile-size=24 tilesets/level-diffuse.png
bench.exe flowfield --script=my_field.lua --size=256 flowfield_mine.png
bench.exe eye_positions --write             :: run from the game directory
bench.exe apply_patch my_changes.diff        :: patches data/level-catacombs
bench.exe check_level                       :: checks every level in levels.json, exit code 2 on findings
bench.exe convert_music my_song.mp3          :: writes data/music/my_song.ogg
bench.exe convert_music my_song.mp3 --normalize   :: the same at -16 LUFS
bench.exe convert_music --normalize-folder   :: brings data/music to -16 LUFS, backups in the settings folder
bench.exe audio_report                      :: loudness and peak of every music and sound file, with flags
bench.exe extract_translations              :: adds new source strings to every locale file
bench.exe extract_translations --locale de  :: creates or updates data/locale/de.json only
bench.exe update                            :: updates the game directory to the latest build (Windows only)
bench.exe play --map=data/level-catacombs/catacombs.tmx --checkpoint=2   :: plays the level of a map
bench.exe release deploy --executable=build_rel\deceptus.exe --to=..\build   :: deploys a build, e.g. from an ide's build step
bench.exe release steamdeck --close-game    :: installs the latest linux build on the steam deck set on the release page
bench.exe make_media --start 4 --duration 4 --stills 4,5,6,7 --hero-still 6 --install   :: Windows only
bench.exe <command> --help                  :: a plugin's arguments
```

`bench.exe` in this directory is the prebuilt Windows executable. It is linked statically
and needs no other files. On Linux and macOS, build it as described under [Building it](#building-it)
and run `bench` with the same commands.

On Windows the bench is a console program, so its commands print into the terminal they run in.
Started without a command from the explorer or a shortcut, it closes the console Windows opened for
it and shows only its window.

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


## Translations

The game looks every text up by its English source text, so the locale files map source text to
translation, and an empty translation shows the English text. The workflow follows Qt's tools:

1. **Update from Sources** (or `bench.exe extract_translations`) plays lupdate's part. It
   collects the literals of `tr()`, `sftr()`, `setTitle()`, `setCaption()` and `updateRowLabel()`,
   the `._text` of menu labels, the string tables translated entry by entry, the dialogue
   (`00`, `01`, ...) and button hint (`text`, `text_0`, ...) properties of the TMX maps and the
   names and descriptions of items, treasures and achievements. New strings are added to every
   locale file with an empty translation. Strings the sources no longer contain are kept and
   marked obsolete, since a gap in the extraction looks the same as a reworded line;
   `--prune` drops them.
2. The page plays Linguist's part. Pick the locale; the list shows each string's state
   (untranslated, translated, translated with a warning, obsolete), the filter narrows it by
   text or to untranslated strings. The selected string shows its source text, where it was
   found and the translation to edit. **Next Untranslated** (Ctrl+Enter) moves on like
   Linguist's "done and next", Ctrl+Up and Ctrl+Down step through the list.
3. Each translation is checked like Linguist does: placeholders (`{}`, `%s`, `%d`, `%1`), leading
   and trailing white space, the ending punctuation (a Japanese full stop matches a Latin one)
   and the number of line breaks.
4. **Save** (Ctrl+S) writes the file in the format the extraction writes: keys sorted, two
   space indent, characters such as Japanese unescaped and the file's line endings kept, so
   saving an unchanged file changes nothing. Sections such as `@font` and `@line_break` are
   kept as they are. A development build of the game adds strings it finds without an entry at
   the end of the file; the next save sorts them in.

Segoe UI has no Japanese characters, so the bench adds the ones the locale files use from
Yu Gothic, Meiryo or MS Gothic, whichever Windows has. Linux and macOS have none of these fonts,
so there the bench draws with imgui's built-in font, without Japanese characters and icons.

## Music

The game plays its music from Ogg Vorbis files in `data/music`. The **Music Converter** page turns
an mp3, wav, flac or ogg file into one, without ffmpeg or any other program: decoding and
encoding are linked into the bench.

- **Input** is the file to convert. Choosing it sets **Output** to `data/music/<name>.ogg`, or to
  the input's directory when there is no game directory; change it afterwards if needed.
- **Quality** uses the scale of `oggenc -q` and `ffmpeg -qscale:a`, from -1 to 10. The default, 5,
  is what `ffmpeg -i input.mp3 -c:a libvorbis -qscale:a 5 output.ogg` gave, about 160 kbit/s for
  stereo music.
- **Convert** runs in the background with a progress bar, and **Cancel** stops it. The file is
  written under a temporary name first, so a failed or cancelled conversion leaves an existing
  output as it was. Mono and stereo files are converted; the sample rate stays as it is.
- **Normalize loudness** brings the music to the **Target**, -16 LUFS by default, while it is
  converted. The output reports the input's loudness and sample peak and the gain applied.

### Loudness

Loudness is the integrated loudness of ITU-R BS.1770-4, the measure of EBU R128, computed by the
bench itself: the K-weighting filters with coefficients derived for the file's sample rate,
mean square over 400 ms blocks every 100 ms, an absolute gate at -70 LUFS and a relative gate
10 LU below the blocks above it. Left and right have the weight 1; mono and stereo files are
measured. It matches ffmpeg's `ebur128` filter to 0.1 LU on the same samples. ffmpeg's ogg decoder
drops a few dozen samples at the end that SFML's keeps, so on a file of barely more than a block
the two can differ by an extra block (`boom.ogg`: -10.6 here, -10.1 in ffmpeg).

A gain never lifts the sample peak above -1 dBFS: when the target asks for more, the gain is cut
there and the output says so (`reduced to keep the peak at -1 dBFS`), and the music stays below
the target. A file that already peaks above -1 dBFS is not raised at all, but is not lowered for
the ceiling either.

**Normalize Folder** works on a folder of ogg files, `data/music` by default, with the target and
quality above. Each file more than 0.5 LU off the target is encoded again in place, through a
temporary file like a conversion, and the output lists every file's loudness before and after.
Files within 0.5 LU, files the peak ceiling already holds back, and files too short or silent to
measure stay as they are, so a second run changes nothing; every re-encoding of a lossy file costs
a little quality. The replaced files are copied to
`audio_backups/<yyyymmdd-hhmmss>/<folder name>/` in the settings folder first: kept outside
`data`, they are never deployed, packed or committed by accident.

```bat
bench.exe convert_music <input> [<output.ogg>] [--quality=<-1 to 10>] [--normalize[=<lufs>]]
bench.exe convert_music my_song.mp3 --normalize            :: data/music/my_song.ogg at -16 LUFS
bench.exe convert_music my_song.mp3 --normalize=-14
bench.exe convert_music --normalize-folder                 :: data/music at -16 LUFS
bench.exe convert_music --normalize-folder my_music --target=-18
```

A target is written with `=`. `--normalize` without one takes the next argument as its value, so
put it after the files.

## Audio report

The **Audio Report** page measures every ogg file in `data/music` and `data/sounds` in the
background when it is first opened (**Scan Again** repeats it) and lists each file's duration,
integrated loudness and sample peak; a click on a column header sorts by it. Sounds shorter than
one 400 ms block have no integrated loudness and show `too short`; `silent` means no block passed
the gates. Three things are flagged:

| Flag | Files | When |
|-|-|-|
| `above` / `below the target` | music | more than 1 LU off the **Music target** (-16 LUFS by default), twice the tolerance Normalize Folder leaves, so freshly normalized music is never flagged |
| `peaks at full scale` | effects | the sample peak reaches -0.1 dBFS: mixed with music or another effect the sum clips |
| `below its group` | effects | more than 12 dB below the median loudness of the other files of its group |

An effect's group is its file name without the variant and side markers at its end: trailing
`_<number>`, `_l` and `_r` parts are dropped one after another, so `player_footstep_grass_l_0` and
`player_footstep_grass_r_2` are both `player_footstep_grass`, `weather_thunder_03` is
`weather_thunder` and `mechanism_cannon_boom_1` stays apart from `mechanism_cannon_1`. Comparing
with the median of the others keeps a single quiet variant from pulling the reference down to
itself. Files that are too short to measure are not compared, which leaves out most footsteps and
sword swings.

The report changes nothing by itself. **Set Gain** encodes the selected file again in place, at
quality 5, with the gain in decibels, through a temporary file and with the replaced file copied to
`audio_backups/<yyyymmdd-hhmmss>/` in the settings folder like Normalize Folder. The gain never
lifts the sample peak above -1 dBFS; a file that already peaks there is left alone and the page
says why. The row shows the new measurement afterwards.

`bench.exe audio_report [--target=<lufs>]` prints the same table and flags and exits with 0.

## Level patches

The level patcher hands TMX edits made on one branch to someone on another branch without a
full merge. Create the patch on the branch with the changes:

```bat
git diff master -- data/level-catacombs/ > data/level-catacombs/add_chest_room_props.diff
```

Without git, `diff -u original/catacombs.tmx modified/catacombs.tmx` or WinMerge's
**Tools > Generate Patch** produce the same format.

To apply it, copy the patch into `data/level-catacombs/`, pick it on the **Level Patcher** page
(the refresh button next to the list re-reads the directory) and press **Apply Patch**. The log reports each hunk as
`applied`, `already applied` or `FAILED`.

- The line numbers in `@@` headers are ignored: each hunk is searched by its context and removed
  lines anywhere in the file. A hunk whose result is already there counts as already applied.
- Only the file name of a patched path is used; every file is looked up in the level directory.
- A file is written only when none of its hunks failed and at least one applied. The previous
  version is kept as `<file>.bak`; line endings and the final newline stay as they were.
- When no hunk of the whole patch failed, the patch moves to `applied_patches/` so it is not
  offered again. Files of a multi-file patch are handled one by one, so a failure in one file
  does not undo another file that was patched.
- Tile data repeats a lot. A hunk whose context lines are not unique in the file is applied at
  the first match, which may not be the place it was made for; check the result in Tiled.

## Level checks

A level that comes over from `deceptus_game` can break the engine side without any error: the
engine finds mechanisms by their TMX object name, so a renamed or doubled name leaves a lever,
dialogue or door silently doing nothing. The **Level Checks** page runs four checks on a level
from `levels.json`, or on a map and level script picked by hand, and lists the findings per
check with the file, line and object, so they can be found in Tiled or the script.

| Check | Command line name | Finds |
|-|-|-|
| Duplicate Object Names | `duplicate_names` | names used by more than one object of the map, each with its id, layer and position; unnamed objects such as platform nodes are left out |
| Script References | `script_references` | names `level.lua` resolves that the map does not have: `setMechanismEnabled` and `setMechanismVisible` in the layer they name (`imagelayers` for an image layer), `showDialogue` in `dialogues`, `object_id == "..."` in any layer; commented-out calls are skipped |
| File References | `file_references` | files the map refers to that are missing, resolved the way the engine loads them: `script` under `data/scripts/enemies/`, `sample`, `sample_open`, `sample_locked` and `filename` under `data/sounds/`, `texture` on the `static_lights` and `lights` layers under `data/light/` and elsewhere relative to the game directory, like `flowfield_texture`, `normal_map` and `texture_normal`; tilesets and image layers relative to the map, images inside a tileset relative to the tileset |
| Property Names | `property_names` | object properties nothing reads, such as `segmens` for `segments`: the engine ignores them and the object keeps its default. A name is known when the engine's sources quote it (collected when the bench is built), or when the object's enemy script or a script that one requires mentions it; a similar known name is suggested |

The level script is the `level.lua` next to the map, as in the game. Some findings are old and
known (the catacombs have three script references to objects that no longer exist, and both
large levels reuse names such as `enter_area_a`), so after a sync compare the findings with
those on `master`: they have to match, not merely be few.

```bat
bench.exe check_level                                       :: every level in levels.json
bench.exe check_level data/level-catacombs/level.json      :: one level
bench.exe check_level ../deceptus_game/levels/catacombs/catacombs.tmx --script=data/level-catacombs/level.lua
bench.exe check_level --checks=script_references,file_references
```

The command prints the same findings and exits with 2 when any check found something, so CI can
run it.

## Configuration

The Configuration page lists the files of `data/config` on the left and edits the selected one on
the right. `levels.json` is the Level Selector's and `menu_transitions.json` the Menu Transitions
page's, as a note under the list says.

- **Schemas.** What each key is, its type, default, range, unit and a short help text is written
  down once in `plugins/configuration/configschemas.cpp`, from `doc/configuration`. Change both
  together when the game reads a new key.
- **Rows.** A number is a field plus a slider, a flag a checkbox, a fixed list a combo box. The
  pane at the bottom explains the row under the pointer, or the one being dragged. Rows are grouped
  the way the docs and the game's own F3/F7 editors group them. Lists of records (achievements,
  treasures, footstep surfaces, splash layers and save slots) get a list with Add, Remove,
  Up and Down, and the rows of the selected record. A tailored view of one file would be a class of
  its own that the page picks by file name before the generic `ConfigEditor`.
- **Missing and unknown keys.** A documented key missing from the file shows its default, dimmed,
  and is only written once it is changed. A key the docs do not know is listed read-only under
  "Not documented" and kept when saving.
- **Validation.** A value of the wrong type, outside its documented range or not one of its choices
  is marked at its row, and Save stays disabled until it is fixed.
- **Saving.** Save shows the changed keys, old and new value, before it writes, and logs them to the
  Output. Only the changed values are rewritten, so the file keeps its key order and layout. A file
  changed outside the bench is reloaded when the page is shown again, or reported if there are
  unsaved edits.
- **Your settings.** The game reads `game.json`, `controls.json` and `savestate.json` from its
  settings folder, `%APPDATA%\deceptus-dev\settings` for development builds and
  `%APPDATA%\deceptus\settings` for release builds, and copies them from `data/config` only when
  they are missing. The list shows those copies first, for the build chosen above them, and the
  repository's files below as the defaults. Reset to Defaults copies the repository's file over
  yours after asking. Settings for a single run belong in Run Setup.
- **The game's saved tuning.** The game's Save Configuration in the F3 camera and F7 physics editors
  writes `data/config/camera.json` and `physics.json` into the folder it runs from, the deploy
  folder in Settings. When that copy differs from the repository's, the page lists the differing
  keys with both values, and Use the Game's Values copies it into the repository, as the Release
  page's copy back does.

## Tiled

The repository's `deceptus.tiled-project` has two commands that run the bench on the open map
(Tiled's **File > Commands**, or the command button in the toolbar; Tiled saves the map first and
shows the output in its **Debug Console**):

| Command | Shortcut | Runs |
|-|-|-|
| Play level | F5 | `bench.exe play "--map=%mapfile"`: the game in the map's level |
| Check level | F6 | `bench.exe check_level "%mapfile"`: the level checks on the map |

Both run `tools/bench/bench.exe` in the repository (`%projectpath`), in the repository as
working directory, so the bench finds `data` and `levels.json` there. Tiled assigns no
function keys of its own besides F2 (rename), so F5 and F6 clash with nothing; F5 matches Play in
the bench.

The artists' repository, `deceptus_game`, has no Tiled project of its own. To get the same
commands there, add them in Tiled's **Edit Commands** dialog (they are then kept in Tiled's own
settings rather than a project) with the engine checkout as executable and working directory,
e.g. for an engine in `D:\deceptus\deceptus_engine`:

- Executable `D:\deceptus\deceptus_engine\tools\bench\bench.exe`
- Arguments `play "--map=%mapfile"` or `check_level "%mapfile"`
- Working directory `D:\deceptus\deceptus_engine`
- Shortcut F5 or F6, **Save map before executing** and **Show output in Console view** on

A map from `deceptus_game` starts the engine's level whose map has the same file name, so the game
plays the engine's copy of it: sync the level first to play the latest change. The level checks
run on the artist's map itself.

The other way round, the bench opens maps in Tiled: the button next to the toolbar's level
picker opens the selected level's map, and **Level Checks** has one next to every finding in a
map. Tiled's command line takes only files, so it opens the map and cannot select the object; the
button's tooltip names the object to look for. Tiled runs on its own, not as the toolbar's game,
and stays open when the bench closes. The buttons are disabled while Tiled is not found: set
**Tiled** in Settings, or leave it empty for the one installed in `%ProgramFiles%\Tiled` or
`%LOCALAPPDATA%\Programs\Tiled` on Windows, `tiled` on the PATH on Linux and macOS, or
`/Applications/Tiled.app` on macOS.

## Run setup and release

The toolbar builds and starts the selected platform; the **Run Setup** page has a **Build** and a
**Start** button for every platform, and the window and splash screen choices of a start. One
build or game runs at a time, and **Stop** ends it at once, together with everything it started.

| Platform | Build | Start |
|---|---|---|
| Windows, on Windows | Visual Studio's CMake configures and builds `build_windows` in the repository | the **Windows Game** executable |
| Linux, on Windows | `docker/Dockerfile.dev` as image `deceptus-engine-dev`, then `docker/build.sh` in it into `build_linux` | `build_linux/deceptus` in the same image; its window shows through WSLg |
| Linux, on Linux | the system's CMake configures a Release build in `build_linux_native` and builds it | the **Linux Game** executable |
| macOS, on macOS | the system's CMake configures a Release build in `build_macos` and builds it | the **macOS Game** executable |
| WebAssembly | `emscripten/emsdk` builds `build_wasm` | `lab/wasm_browser_test/serve.py` serves it and the browser opens the page |
| Switch | `devkitpro/devkita64` (the tag `.github/workflows/switch.yml` pins) builds `build_switch_engine` | Ryujinx runs `deceptus.nro` |

On Windows, **Build**, **Play** and **Package Release** check first whether the programs they need
are there. When some are missing, one dialog lists them for every platform, with their size, place
and license terms, and **Accept and Install** installs them with winget and then goes on with the
build or start:

| Needed for | Program | Goes into |
|---|---|---|
| Building Windows | the newest Visual Studio Build Tools (compiler and CMake, several gigabytes) | `build_tools/msvc`; the Windows SDK and the installer always into `Program Files` |
| Building Windows | Git, which fetches the libraries | `build_tools/git` |
| Building Linux, WebAssembly and Switch, starting Linux | Docker Desktop | `Program Files`; it has to be started and set up once by hand |
| Starting WebAssembly | uv | `build_tools/uv` |

`build_tools` is in the repository and ignored by git. What is already installed is used as it is,
wherever it is. Remove the Build Tools in Windows' list of installed apps rather than by deleting the
folder. When Docker is installed but not running, the build says so. Ryujinx, which starts the
Switch game, is set in Settings. Linux and macOS use the programs of the system.

Each system offers its own game and the containers; the Linux container needs WSLg, so it is
offered only on Windows, and a Linux host builds the Linux game natively instead (in
`build_linux_native`, since `build_linux` holds the container's CMake cache). Building and
starting call CMake, Docker and uv directly, not the scripts in the repository.

- The **Windows Game** (set in Settings; **Linux Game** or **macOS Game** there) is `deceptus.exe`
  (`deceptus`) in the game directory, the one holding `data`, until a build of the system's own
  game or a deploy succeeds; then it is that one. A game without `data`
  next to it runs in the repository.
- The toolbar's level list is `data/config/levels.json`; **Main menu** starts the game as usual. A
  level can start at a checkpoint. **Reload levels.json** on Run Setup reads the list again.
- `bench.exe play --map=<map.tmx> [--checkpoint=<index>]` starts the system's own game in the level
  whose level json names that map, without a window: with the same launch configuration as
  **Play**, the game's output printed, and the game's exit code as its own. A map from another
  checkout, such as `deceptus_game`, starts the level whose map has the same file name. The game is
  the one next to the data directory, else `deceptus.exe` (`deceptus`) in the deploy folder, else
  the repository's build of the system's own game; `--executable=<game>` names another. `--dry-run` prints the level and
  the launch configuration without starting anything.
- **Windowed** and **Window size** override the player's window settings; **Skip the splash
  screen** is on by default, since a start from the bench is about the level.
- **Play** and **Start** write these choices as a launch configuration
  (`doc/launch_configuration.md`) to `%TEMP%\bench_launch_configuration.json` and start the
  desktop game with `GAME_LAUNCH_CONFIGURATION` pointing at it (the Linux container gets
  the file mounted). The variable is set for the game process only, and the game never saves
  these choices into the player's settings. The WebAssembly and Switch builds start as usual.
- The **Release** page (Ship group) has **Deploy**, which copies the repository's `data`, the
  game with the libraries and symbols next to it, and the `bench.exe` the engine's build put next
  to the game into the deploy folder, the folder the game is run from. Only missing or changed files are copied, so a deploy after a data change is quick; afterwards the
  game is the deployed one. Only `.dll` libraries and `.pdb` symbols are copied with the game,
  so on Linux and macOS a deployed development build still finds its libraries in the build tree.
- The game saves tuning, such as `data/config/camera.json` and `data/config/physics.json`, relative
  to its working directory, so into the deploy folder. A deploy keeps a data file there that is
  newer than the repository's and differs from it: the Output warns `kept the game's newer <file>`
  and the summary counts it. **Overwrite newer files** on the Release page (`--overwrite` on the
  command line) replaces such files with the repository's anyway. **Copy Back to Repository**
  lists what the last deploy kept, or what **Find** finds in the deploy folder's `data/config`, and
  copies it into the repository's `data` with its time, so the next deploy finds both current.
- **Package Release** on the same page builds the shipping game (`DECEPTUS_DEVELOPMENT_MODE=OFF`,
  data packed into `data.pak`) into `build_release` (`build_linux_release`, `build_macos_release`)
  and collects the game and `data.pak` in `release/<platform>`, e.g. `release/windows`.
- `bench.exe release deploy --executable=<game> [--to=<deploy folder>]` deploys without a
  window, for an IDE's build step. Run it from the
  repository. A bench that is open in the deploy folder, or is running the deploy itself, is
  renamed to `bench.exe.previous` and replaced; the next start uses the new one, and the next
  deploy removes the renamed copy once it is closed. A game built with `BUILD_DEVELOPER_TOOLS=OFF`
  has no bench next to it, and the deploy folder's bench stays as it is. Only the game's own `.pdb` is copied next to the libraries, not other programs' symbols in
  the build folder. It exits with 0 when files of the game's were kept, which is no failure, and
  with 2 only when a file could not be copied.
- Everything they run writes to the **Output**, each command's line first.

Closing the bench leaves a running build or game running.

### Steam Deck

**Install on Steam Deck** on the Release page puts the latest Linux build of the release (see the
root README's *Get a Build*) on a Steam Deck and adds it to Steam's library, with a cover, a wide
cover, a banner, a logo and an icon from `steam/` in the repository, which the Linux package carries:

1. The bench logs in over ssh with the system's own `ssh` (Windows 10 and 11, Linux and macOS ship
   it), with the address, user and password set on the page. A password is handed to `ssh` by the
   bench itself, which `ssh` runs as its askpass program; with an empty password `ssh` uses your
   key. The password is kept in the bench's settings file (`play.json`).
2. The Deck downloads `deceptus-linux.zip` from the release itself and unpacks it next to
   `~/Games/Deceptus`. The installed game is replaced only when the new one needs no newer C or C++
   library than SteamOS has and finds every library it links; otherwise it stays.
3. A non-Steam game named Deceptus that starts `~/Games/Deceptus/run.sh` is added to every Steam
   account on the Deck, or updated, keeping what the player set. Steam rewrites its list of non-Steam
   games when it exits, so it is closed for that and started again: game mode starts it by itself,
   the desktop gets it started. That happens only when the entry is new or changed; later installs
   only refresh the artwork.

The scripts that run on the Deck are `plugins/play/steamdeckinstall.sh` and
`plugins/play/steamshortcut.py`; the build puts them into the bench. A game running on the Deck stops
the install, unless **Close the game if it runs on the Deck** (`--close-game`) is on.
`bench.exe release steamdeck [--close-game]` does the same without a window; its exit code is
the install's, or 255 when `ssh` cannot reach the Deck or log in.

The Deck needs ssh once: in Desktop Mode's Konsole, `passwd` sets the password and
`sudo systemctl enable --now sshd` starts ssh, also after restarts.

## Update

Every push to `master` puts its Windows build on the GitHub release tagged `latest` as
`deceptus-windows.zip`, holding the game, its data, the bench and `update_list.json`; the other
platforms put theirs next to it (`.github/workflows/publish.yml`). The **Update** page brings
such a game directory up to the latest build:

1. It asks GitHub for that release's Windows file. The file's label names the build number,
   commit and time, e.g. `Windows, build 812, da7e198d, 2026-12-03 05:38 UTC`, and the page shows
   it with the time the file was published as soon as it is first opened; **Check Again** asks
   once more. The release only ever holds a build that succeeded.
2. **Update** downloads the build's zip into `.update` inside the game directory and unpacks it
   there.
3. Every entry of `update_list.json` (files or whole directories, relative to the game
   directory) moves into `backups\backup-<yyyymmdd>` (`-2`, `-3` for further updates on the same
   day), and the build's entry moves into its place. The list names only what the build owns:
   `data/level-catacombs` is left out apart from its tilesets, so levels changed in the game
   directory survive an update. The game directory's own list is used, or the build's if it has
   none; the list replaces itself, so a new build can add entries.
4. `.update` is removed.

Installing only renames files on one disk, which also works for running programs: the running
bench replaces itself (it keeps running from its backup copy; restart it to use the new
version), and so does a running game. When a rename fails, typically because a program holds a
file of the game open, every rename done so far is undone and the game directory stays as it
was. **Cancel** stops the download or unpacking; installing is never interrupted.

The page refuses a git checkout, whose game files are tracked sources rather than an
installation. `bench.exe update [--directory=<game directory>]` runs the same update
without a window.

The page exists only on Windows: it downloads over HTTPS through WinHTTP, and the libraries the
bench links bring no HTTPS client for other systems. The zip it installs is a Windows build anyway.

## Recording

The **Recording** page replaces `lab/record_gameplay` and `lab/media_assets`. It records the game
once into a lossless master and derives every publishable asset from that master, as often as
needed with other choices, without playing again. The page exists only on Windows: the capture,
the master's compression and the MP4 encoder are Windows APIs (Windows.Graphics.Capture, the
compression API and Media Foundation), with nothing comparable linked on Linux or macOS.

**Record** starts the **Windows Game** like the Play page does, with a launch configuration
(`doc/launch_configuration.md`) that picks the **Level** and **Checkpoint**, a window of
**Width** x **Height** (1280x720 by default, twice the engine's 640x360 view) and no splash
screen. Once the game logs `level loading finished` and the **Settle time** has passed, the game
window comes to the front and its client area is captured at 60 fps for **Duration** seconds;
play the game meanwhile. Without a level the recording starts when a level is loaded from the
menu. **Close the game afterwards** ends it when the capture is done. The game is the toolbar's
game like any other: its output goes to the output panel, **Play** waits until it has ended, and
**Stop** in the toolbar ends it, keeping the frames captured so far in the master.

- The capture uses Windows.Graphics.Capture, which reads the window's own surface from the
  desktop window manager. Another window on top of the game, the bench included, never ends
  up in the recording, unlike the old screen-region capture, which had to keep the game topmost
  and checked that nothing covered it. A minimised window is restored first, since it shows no
  picture. The mouse pointer is left out.
- Only the client area is kept, located through `GetClientRect`, `ClientToScreen` and the
  window's extended frame bounds, so neither title bar nor border reaches the master. The capture
  thread is per monitor DPI aware: a DPI unaware thread gets window coordinates scaled to 96 DPI
  while the captured surface is in physical pixels, which at 125% would cut the wrong region.
- A capture tick that comes late, because the system was busy, repeats the newest picture for
  the ticks it missed, so the master keeps the game's real timing; the log reports how many
  frames that were. The window must keep its size during the recording.

The master is `<Output>/master.frames` (`output/recording` in the repository by default, which
git ignores). It holds the exact RGBA pixels, each frame stored as its exclusive or with the
frame before and compressed with the Windows compression API (XPRESS) on several threads. Where
the picture holds still the difference costs almost nothing; where the camera pans a frame
costs about what it costs compressed on its own.

**Make Media** (or `bench.exe make_media`) derives from the master:

| Asset | What it is | Used for |
|-|-|-|
| `stills/still_<t>s.png` | full resolution frames at the **Stills** timestamps | picking a hero image, itch.io screenshots, bug reports |
| `screenshot.png` | the **Hero still**, the first still unless set | README hero image |
| `thumbnail.png` | the hero still at 640 pixels wide | small previews |
| `gameplay.mp4` | H.264 High profile at full resolution, from the Media Foundation encoder Windows ships, quality based rate control (**Video quality**, 90 by default, in place of x264's CRF 18), movie header in front like ffmpeg's `+faststart` | websites, Discord, the README link |
| `gameplay.gif` | animation within the **GIF budget**, 8 MB by default | README |
| `gameplay_itch.gif` | animation within the **itch.io budget**, 3 MB by default | itch.io, which takes images only and caps uploads at 3 MB |

WebM is gone: Windows has no VP9 encoder, and the README cannot embed video anyway (GitHub strips
`<video>`), so only the MP4 link and the images matter.

The animations use the **Frame rate** (20 fps by default; GIF frame durations are hundredths of a
second, so only 50, 25, 20, 10 and 5 play steadily), cut from **Start** for **Length** seconds
when those are set. Downscaling averages the pixels each target pixel covers, like ffmpeg's
`area` scaler: halving 2x tile art returns the identical pixel per 2x2 block while text and shader
output are antialiased.

The GIFs are written with [gif-h](https://github.com/charlietangora/gif-h) (public domain,
fetched at a pinned commit). Every frame gets its own median-cut palette from the pixels that
changed since the frame before, and unchanged pixels are written transparent, which is what
`palettegen=stats_mode=diff` and `paletteuse=diff_mode=rectangle` did. There is no dither: it
changes every pixel of every frame and defeats the compression. When a GIF misses its budget the
ladder gives up palette size first (256, 128, then 64 colours; gif-h's palettes are powers of
two), then frame rate, and only then width, down to 640 pixels (**GIF width** starts it lower).
The itch.io GIF skips rungs the README GIF already found too large. When nothing fits, the
smallest attempt is kept and the log says so.

**Install into doc/screenshots** copies `screenshot.png`, `gameplay.gif` and `gameplay.mp4`,
what the README references, into `doc/screenshots/`; everything else stays in the output
directory.

Without a window: `bench.exe make_media --help` lists the options, which follow the old
script (`--input`, `--output-directory`, `--assets`, `--stills`, `--hero-still`, `--fps`,
`--start`, `--duration`, `--gif-width`, `--gif-megabytes`, `--itch-megabytes`,
`--video-quality`, `--install`). Recording itself needs the page, since the game is played while
it records.

## Building it

The bench is a CMake project of its own that builds on Windows, Linux and macOS. It fetches
SFML (whose audio module builds ogg, vorbis and flac from source) and Lua, and uses the engine's
copies of imgui, tinyxml2 and nlohmann json from `thirdparty/`. On Windows it also fetches miniz
(which unpacks the update page's release zip) and gif-h (which writes the recording page's GIFs).
Everything is linked statically, so the executable needs no other files; on Linux the C++
runtime is linked in too, while the C library, X11, OpenGL and udev that SFML's window needs stay
the system's.

The engine's own build builds it too: on Windows, Linux and macOS the root `CMakeLists.txt` adds
this directory as a separate CMake build (`ExternalProject_Add`) in `bench_build` inside the
engine's build directory, with the same generator, configuration and compiler, and copies the
executable next to the game's, e.g. `build/Release/bench.exe` beside `build/Release/deceptus.exe`
with Visual Studio or `build/bench` beside `build/deceptus` with Ninja. It has to be a build of
its own because the game links SFML as shared libraries and the bench links it statically, and one
CMake tree builds SFML only one way. Every build of the engine hands the bench to its own build
system, which rebuilds only what changed, so a build without changes stays quick. `cmake --install`
of the engine installs it next to the game, which is how the Windows build on the release gets it, and the CI of
every desktop platform builds it with every pull request. Configure the engine with
`-DBUILD_DEVELOPER_TOOLS=OFF` to leave it out; the WebAssembly and Switch builds never build it.

The name is set once, as `TOOL_NAME` in `toolname.cmake`, which both this directory's
`CMakeLists.txt` and the engine's include: the executable, its command line, its settings folder
and every text the code shows derive from it. What cannot read it spells it out and has to change
with it: this directory's name, `update_list.json`, `.github/workflows`, `deceptus.tiled-project`,
`data/level-catacombs/generate_ao.bat` and the documentation in `doc/`, `lab/` and the READMEs.

Windows has pages Linux and macOS do not: **Recording** and **Update** use Windows APIs (see their
sections), so their sources are compiled and the pages registered only there. The code that
differs per system sits behind one interface each: `core/process_windows.cpp` and
`core/process_posix.cpp` start programs (`childprocess`, `detachedprocess`), and
`plugins/play/nativebuild_<system>.cpp` say which platforms the system builds and how its own
game is built, and `plugins/play/buildtools_windows.cpp` and `buildtools_posix.cpp` find the tools
that build and start the game on every platform. Smaller differences (the settings folder, the running executable's path, the
browser, the window icon) are `#ifdef`s in their one source file.

It still builds on its own, without the game. On Windows, use a CMake that knows your Visual
Studio version; the one that ships with Visual Studio always does. `bench.exe` in this directory
ships prebuilt for the Tiled commands and for anyone without a build, so copy a new build here
whenever the sources change:

```bat
cmake -S tools/bench -B build_bench -A x64
cmake --build build_bench --config Release
copy build_bench\Release\bench.exe tools\bench\
```

On Linux, install a compiler with C++23 (GCC 14 or newer) and the development packages SFML's
window needs, the ones `.github/workflows/linux.yml` installs (on Ubuntu `libx11-dev
libxrandr-dev libxcursor-dev libxi-dev libudev-dev libgl-dev` and friends). On macOS the Xcode
command line tools suffice. Then:

```sh
cmake -S tools/bench -B build_bench -DCMAKE_BUILD_TYPE=Release
cmake --build build_bench --parallel
build_bench/bench --help
```

The build directory stays out of git. Linux and macOS have no prebuilt executable in the
repository.

The application icon, the game's skull with an amber cog, is `resources/applicationicon.ico`, compiled
into the Windows executable through `resources/applicationicon.rc` and set on the window at start; on
Linux and macOS its largest size, `resources/applicationiconpng.h`, is handed to SFML. Both are
drawn by `resources/make_icon.py` (needs Pillow) from the game's icon, `data/game/deceptus.ico`, and
the cog pattern in the script, scaled to every size with hard pixel edges; change the drawing there
and run it again rather than editing them:

```bat
python tools/bench/resources/make_icon.py --preview icon_preview.png
```

## Adding a plugin

1. Create a directory under `plugins/` with a class deriving from `Plugin`
   (`core/plugin.h`):
   - `commandName()`: the command line name, e.g. `generate_ao`
   - `title()`: the name in the sidebar and above the page, in title case
   - `category()`: the sidebar group, one of the existing ones unless a new group is needed
   - `description()`: one sentence under the title saying what the plugin is for
   - `icon()`: an icon from `core/icons.h`; a new icon is a code point of Segoe Fluent Icons
     added there and to `all_icons`
   - `drawUi()`: draws the page, inside the area below the title
2. Override `runCommandLine()` and `printUsage()` if the tool should also run without a window.
3. Add it to `createPlugins()` in `plugins/plugins.cpp`, next to the plugins of its category,
   and its sources to `CMakeLists.txt`.

Shared building blocks live in `core/`; use them instead of writing a plugin's own, so every
page looks and behaves alike:

- `widgets`: buttons with icons (`iconButton`, `ButtonRole::Primary` for the page's main
  action), icon-only buttons with tooltips, the empty state of a page, status messages, the dim
  hint below a field (`drawHint`) and the text colours of output lines and status messages
- `backgroundtask`: runs work that takes longer than a frame on a thread of its own; the work
  reports lines, a step and a fraction to a `ProgressReport` and hands back a result of its own
  type, and the command line runs the same work with a `ConsoleProgressReport` that prints
- `outputlog` and `outputpanel`: the output below every page that builds, the game and the
  tasks write to
- `icons`: the icon set, all of it baked into the font, so text can carry icons via `iconText()`
- `theme`: colours, fonts and spacing of the light and dark palette; take colours from the
  imgui style or `successTextColour()` and friends rather than hard coding them, so both
  palettes stay readable; `requestGlyphs()` adds characters beyond Latin, such as Japanese,
  to the font atlas
- `sidebarlayout`: the settings column plus main view most pages use
- `filepicker`: browse and pick or name a file, or pick a directory, since imgui has no file dialog
- `pathinput`: the path field every page uses for a file or directory: a text field with a browse
  button that opens a `filepicker`; data paths such as `data/sprites/player.png` stay relative to
  the game directory
- `childprocess`: start a program with extra environment variables and read its output line by
  line on a background thread; `stop()` ends it with everything it started (a job object on
  Windows, a process group elsewhere)
- `textinput`: an imgui text field bound to a `std::string`
- `settingsrows`: rows of named settings (number field plus slider, checkbox, text, choice,
  colour) with group headers, an inline problem per row and a help pane that explains the row
  under the pointer or the one being dragged
- `orderedjson`: nlohmann json whose objects keep their keys in file order
- `jsontextpatch`: json pointers, a diff of two documents, and saving a json file by rewriting only
  the changed values, so hand written files keep their layout byte for byte
- `gamesettingsdirectory`: where the game keeps the player's `game.json`, `controls.json` and
  `savestate.json` (`%APPDATA%\deceptus-dev\settings` for development builds,
  `%APPDATA%\deceptus\settings` for release builds)
- `previewtexture`: shows images larger than the GPU accepts
- `directorysearch`: finds the game's `data` directory from wherever the bench was started
- `levellist`: the levels listed in `data/config/levels.json`, and their names for a list
- `commandline` and `numberparsing`: reading a plugin's arguments
- `utf8`: decoding utf-8 text character by character
- `appearance`: the light, dark and system setting, and the native title bar
- `plugin`: the plugin interface and the shared exit codes

Labels follow one convention: title case for plugin names, buttons, menus and section headings,
sentence case for field labels and messages.
