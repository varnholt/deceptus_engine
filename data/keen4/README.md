# Commander Keen 4 content

This folder holds Commander Keen 4 ("Goodbye Galaxy") converted for Deceptus.
The data comes from the original `EGAGRAPH.CK4` and `GAMEMAPS.CK4` plus the
tables in `KEEN4E.EXE`.

The Keen 4 game content is not covered by the engine license. Use your own copy
of the game and keep the generated files private.

## Progress in short

1. **Levels.** All 19 levels are converted: tile art, background, collision
   mesh, deadly floor, camera room and start position.
2. **Pixel art.** Tiles are drawn at 32 pixels per tile, exactly two times the
   original 16 pixel art, so every source pixel becomes a clean 2x2 block.
3. **Keen.** Keen's own sprite set replaces the engine player art. He walks,
   jumps and pogos with the original frame sizes and offsets.
4. **Items.** Point items, 1UPs and key gems are real pickups. They vanish when
   Keen touches them and add to score, lives or inventory.
5. **HUD.** Every level draws score and lives with a text object.
6. **Enemies.** Slugs, licks and bounders run in Lua and patrol their row.
   One raygun shot removes them.
7. **Raygun.** Keen carries it from the start. The attack button shoots, and the
   shot kills an enemy.
8. **Doors.** Doors that lead inside a level work: stand in the doorway and press
   up to move to the door on the other end.
9. **Exits.** Walking out through the opening in the map frame, or reaching
   the elder, loads the next level.
10. **Poles, ledges, looking.** Keen climbs poles, grabs wall corners and looks
   up and down with the up and down keys.
11. **Not done yet.** The world map, switches, water and tile animations. See
   "Mechanics that still need porting" below.

## Building and running

Build the engine as usual (see the top level `README.md`), then start the first
Keen level with:

```bash
./run-keen4.bat
```

This launches `build/deceptus.exe` with `data/keen4/launch.json`, which starts
in `border-village` and points the engine at Keen's own level list:

```json
{
  "levels": "data/keen4/levels.json",
  "weapons": ["gun"],
  "start": { "level": "border-village" }
}
```

`data/keen4/levels.json` holds all 19 converted levels in map order. It is the
only list Keen uses, so a level name or index never points at an engine level.
The engine's own list, `data/config/levels.json`, keeps its three levels.

Without the launcher, the engine reads the launch configuration from the
environment:

```bash
GAME_LAUNCH_CONFIGURATION="$PWD/data/keen4/launch.json" ./build/deceptus.exe
```

## Regenerating the content

All conversion tools are plain Python scripts in `tools/keen4_import`. They are
run from the repository root:

```bash
python tools/keen4_import/assets.py  --source ../keen/DOSBOX_KEEN4.ZIP   # graphics
python tools/keen4_import/player.py                                       # Keen player art
python tools/keen4_import/enemies.py                                      # slug, lick, bounder
python tools/keen4_import/extract.py --source ../keen/DOSBOX_KEEN4.ZIP   # levels
```

`--source` accepts either the DOSBox zip or a directory with the unpacked
`KEEN4E.EXE`, `EGAGRAPH.CK4` and `GAMEMAPS.CK4`. Run `assets.py` before
`player.py` and `enemies.py`, because both read the exported sprites.

Do not run the importer while the game is running. The development build
watches the data folder and deletes the cached collision meshes; a level that
loses its mesh has no floor.

`tools/keen4_import/README.md` explains the file formats and the offsets that
were verified against the shipped v1.4 data.

## What is converted

| Keen 4 input | Output |
|-|-|
| 16x16 background tiles (1296) | `tilesets/keen4-background.png`, 32px cells |
| 16x16 foreground tiles (2916) | `tilesets/keen4-foreground.png`, 32px cells |
| background plane | Tiled layer `bg` (z=3) |
| foreground plane | Tiled layer `level` (z=19), also the solid layer |
| tiles drawn in front of sprites | Tiled layer `level_front` (z=24) |
| masked tileinfo (solid flags) | `layer_level_solid.obj` collision mesh |
| masked tileinfo (deadly flag) | Tiled layer `level_deadly` and `layer_level_deadly_solid.obj` |
| point items (100 to 5000), 1UP | `Extra` pickups in the `extras` layer |
| key gems (red, yellow, blue) | `Extra` pickups that add `key_red`, `key_yellow` or `key_blue` to the inventory |
| sprite plane enemies (slug, lick, bounder) | Lua nodes in the `enemies` layer with a patrol path |
| level names and dimensions | one directory per level, with `level.json` |
| playable area | a camera room in the `rooms` object group |
| 397 sprites | `sprites/sprite-NNN.png` and `sprites/sprites.json` |
| Keen's own frames | `sprites/player_keen.png`, `sprites/animations-keen.json` |
| enemy frames | `sprites/enemy_keen_slug.png`, `enemy_keen_lick.png`, `enemy_keen_bounder.png` |
| 115 pictures, 3 masked pictures | `pictures/picture-NNN.png`, `pictures/masked-picture-NNN.png` |
| 8x8 tiles (104 + 20 masked) | `tiles/keen4-tile8.png`, `tiles/keen4-tile8-masked.png` |

Sprites keep their native size plus the game's own offsets in `sprites.json`
(`width`, `height`, `x_offset`, `y_offset` and the four `clip` values).

The level tilesets are scaled from 16 to 32 pixels. 32 is an exact two times the
source art, so each source pixel becomes one 2x2 block and nothing is blurred.
The player and enemy frames are also scaled by 4/3 on top of that, so their
frame sizes match the engine's 32 pixel grid.

Masked graphics (sprites, foreground tiles, masked pictures) store their
transparency plane first and the four colour planes after it, so the items and
characters come out without the EGA background.

The world map (map 0 in `GAMEMAPS.CK4`) is not converted.

Every level keeps its original size. Keen 4 pads each one with a frame of
placeholder tiles the game never draws: 972 shows "BLOCK" and 973 shows "EDGE
OF MAP". The importer leaves them out of the tile layers but keeps them in the
collision meshes, so the room stays bounded by the solid edge of the map without
showing the placeholders.

The collision `.obj` files and the `.tmx.crc` cache marker are generated by the
importer. Re-run the importer instead of editing a level's tmx by hand; a tmx
whose crc does not match makes the development build discard the cached meshes.

## Items and score

Every level generated by `extract.py` turns Keen's item tiles into engine
pickups:

| tile property | pickup |
|-|-|
| 21 to 26 (100, 200, 500, 1000, 2000, 5000 points) | `Extra` with that `points` value, art from the tile |
| 27 (1UP) | `Extra` with `life_add: 1` |
| 28 (neural stunner clip) | `Extra` with `ammo_add: 5` |
| 4 (rain drop) | `Extra` with `points: 100`, art from the tile |
| 7, 8, 9 (red, yellow, blue key gem holder) | `Extra` that adds the matching `key_*` inventory item |

The pickup art is the original tile art, so the items look like they do in the
original game. The tile is removed from the `level` layer so it is not drawn
twice, and the pickup disappears when Keen takes it. The points and extra lives
are stored in the save state.

The rain drop is worth 100 points. In the original game every 100th drop also
gives an extra life. This port does not count drops yet, so that bonus is still
missing.

## HUD

The screen shows two plain numbers and no picture:

| object | place | format |
|-|-|-|
| `hud_ammo` | top left, x 8, y 8 | `{ammo}` |
| `hud_lives` | top right, x 632, y 8 | `{lives}` |

Both use `data/fonts/3x5px.ttf` at size 8, in white. The left number aligns to
the left edge, the right number to the right edge, so each stays in its corner
when it gains or loses a digit. The text is drawn after the game ui, so the ui
cannot cover it. The z value of 100 is above the level's own range for the same
reason.

The game ui would draw a status panel behind the numbers: hearts, a stamina bar
and the item frames. Keen does not use any of that, so `launch.json` turns the
panel off:

```json
"GameConfiguration": {
  "hud_show_status_panel": false
}
```

The setting only holds for this run, so the player's own settings file does not
change.

## Enemies in Lua

`extract.py` places one Lua node per enemy in the sprite plane. The node carries
the script name, its damage and the row it patrols (in tiles). The scripts live
in `data/scripts/enemies`:

| script | enemy |
|-|-|
| `slug.lua` | walks its row, turns at the ends |
| `lick.lua` | walks and hops |
| `bounder.lua` | the red ball; bounces while it moves |

All three use `keen4_walker.lua`, which handles the frames, the turn-around and
the drawn hop. A slug or a lick kills Keen on any touch, from above as well: Keen 4
has no stomping. Their collision box is a sensor.

The bounder, the red ball, never hurts Keen. It is `rideable`: its box is solid and
moves as a kinematic body, so Keen lands on it and rides its bounce, as in the
original. One shot still removes it; the original only stuns it.

Each level starts where the original starts it: Keen 4 puts one sprite in the
sprite plane of a level for the start. Its value is 1 in most levels and 2 in
the rest, and it always sits on a floor tile. `extract.py` reads that marker
and uses it for the start position and for the start checkpoint.

Keen has a single hit point. Any hit kills him, like in the original game.
After a death he restarts the same level at its start, because every level gets
an invisible start checkpoint.

## Walking

Keen's walk cycle is his four walk poses once, 90 milliseconds each. The engine's
run animation repeats four poses three times at 55 milliseconds, which made his
legs flicker. A hard landing shows his walking pose for 120 milliseconds instead
of his standing pose for over a second, so the walk continues right after a jump.

## Deadly tiles

Keen 4 marks its water and other deadly tiles in the tile data. The importer turns
them into closed collision shapes around the tile block.

A closed shape only reports a hit when something crosses its outline. Keen who
stands inside a pool never crosses it, so the pool did not hurt him. The player now
also tests his own centre against the deadly shapes each frame. Standing in the pool
dies, as in the original.

## Dying

When Keen loses his last health point he drops out of the level, as in the
original. Nothing holds him on the way down: floors and walls ignore him while he
falls. After about half a second he is out of view, and after one second the
screen fades and the level restarts at the last checkpoint.

The settings are `player_falls_out_of_level_on_death` and
`player_death_fall_acceleration_px_per_s2` in `data/config/physics.json`.

## Wall ledges

Keen grabs a wall corner the way the original does: only while he falls, only
while he pushes towards the wall, and only when the corner passes his hands
(54 to 74 pixels over his feet). He then hangs there with the hang frames. Up or
towards the wall pulls him onto the ledge, down or away from it lets go.

Three rays against the level decide it: one finds the wall face in front of him,
one finds the floor on top of the corner, and two more make sure the space over
the corner is empty. Enemies, platforms and other moving bodies never count as a
ledge.

Pogo, swimming and climbing do not grab. Border Village has no wall corners at
hand height, so there is nothing to grab there. The pyramids do.

## Raygun

Keen starts with the raygun. The `weapons` key in `launch.json` puts it in his
inventory and selects it, so shooting works from the first frame:

```json
"weapons": ["gun"]
```

The attack button is the action slot 1 key, which is left control on the
keyboard. One shot removes an enemy. Bullets also stop at walls and floor.

The shot is Keen's own star sprite (`data/keen4/sprites/player_shot.png`, taken
from sprite 42). Its numbers are in `data/weapons/gun.json`:

```json
{
  "projectile": "data/keen4/sprites/player_shot.png",
  "use_interval_ms": 220,
  "speed_px_per_s": 1600.0,
  "ammo": 5
}
```

`ammo` is the number of shots Keen starts with: 5, as in the original. Every shot
uses one, the count shows in the top left corner, and at 0 the raygun no longer
fires. The stunner clips in the levels add 5 shots each. Leave the key out for a
gun without a limit.

`speed_px_per_s` sets the speed directly. The engine's old shot used a fixed
impulse, which made the small star leave at several thousand pixels per second,
so it looked like a laser beam and not like Keen's shot. Leave the key out to
keep the old impulse behaviour.

Keen shows his own shot pose: the arm goes out and holds for 130 ms
(`tools/keen4_import/player.py`, `SHOOT_FRAME_DURATIONS_MS`). The star next to
that pose in Keen's own animation is the shot itself. The engine draws the shot
as its own projectile, so Keen's pose must not use the star frame. Using it hid
Keen for the second half of the pose and showed only a star.

A shot kills the enemy at once. Old builds crashed when the enemy died during
the physics step. The body is now removed after the step
(`src/game/level/luanode.cpp`, `LuaNode::destroyBody`).

## Doors

Keen 4 marks a door with a 2x2 block in the sprite plane. That block holds the
destination tile, so every door knows where its partner is. `extract.py` writes
both ends as `KeenDoor` objects in the `keen_doors` layer, and the door
mechanism moves Keen to the partner door when he stands in the doorway and
presses up. One press moves him once, so he cannot bounce between two doors.

## Exits

Keen 4 completes a level when Keen walks into the second column of the map frame,
on the left or on the right. The frame is solid except at the level's exit, so
`extract.py` writes every open run of cells there as a checkpoint named `end`.
Reaching an `end` checkpoint loads the next level. A door that leads out of the
level, like the one under Border Village's EXIT sign, simply moves Keen into such
an opening.

Levels with an elder end when Keen touches him (sprite value 4; the janitor in
Pyramid of the Forbidden sits there as well). The elder is not drawn yet, so the
spot is invisible. Miragia has no opening in its frame: its exit depends on the
appearing and disappearing tiles, which are not ported yet.

## Poles

Keen 4 marks pole tiles with tile property 1. `extract.py` writes every vertical
run of them as a `ClimbPole` in the `climb_poles` layer. Up grabs a pole at his
hands, down grabs one that goes on below his feet. On the pole up climbs and down
slides three times as fast; he passes through floors on the way. Jump leaves the
pole, so does sliding past its lower end or stepping left or right onto a floor.
After a jump he cannot grab a pole for a quarter second, as in the original.

## Looking up and down

With `look_with_up_down` in `launch.json`, holding up or down while Keen stands
still moves the camera, as in the original: up to 54 pixels up and 214 pixels
down. Keen shows his look-up and look-down poses meanwhile.

## Mechanics that still need porting

The tileinfo misc flag is preserved in the source data and the importer knows
where it lives. These are not implemented yet:

- gem doors that need a key
- switches and bridges (5, 6, 15)
- water entrances (11-14), messages and teleporters
- Miragia's exit and the elder art
- the remaining sprite plane objects: raygun, mines and Miragia tiles
- tile animations (animation plane and next tile plane)
- the world map and level transitions
- Keen's bitmap fonts: their chunks in `EGAGRAPH.CK4` are not laid out like the
  documented id font format, so `assets.py` skips them and text keeps using the
  engine's fonts

## Pogo stick

Hold the pogo key and Keen bounces as long as he touches the ground. While he
is in the air he keeps the stick out and can steer left and right. The `pogo`
action is bound to `C` on the keyboard and has no controller binding.

The stick has its own frames: `player_pogo_up_l/r` show the extended stick and
`player_pogo_down_l/r` the compressed one when Keen comes down. They come from
Keen's own sprites 87 to 90. The bounce strength is
`player_pogo_bounce_factor` in `data/config/physics.json`; with gravity 8 it
reaches about four tiles.
