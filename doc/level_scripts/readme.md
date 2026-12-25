# Deceptus Level Scripts

Each level can have a `level.lua` script to drive logic that is not covered by standard mechanism behavior.
For example, you might want to close a door or activate an enemy when the player moves to a certain position.
All that 'custom' logic goes into the level script.


## Gameplay progress

Use `progress` for completed encounters, opened objects, and other named facts. These are
separate from inventory, treasures, and the serialized state owned by individual mechanisms.
Use a unique name such as `catacombs_monk_encounter_complete` so unrelated levels do not share a fact accidentally.

```lua
if not progress.completed("catacombs_monk_encounter_complete") then
   -- start the encounter
end

-- mark completion when the encounter finishes
progress.complete("catacombs_monk_encounter_complete")
```

`progress.completed(id)` returns a boolean. `progress.complete(id)` returns true only when
the fact was newly completed. `progress.reset(id)` removes a fact and returns whether it existed.
IDs must be nonempty strings. All three functions operate on the current save slot.

Changes take effect immediately and remain available when scripts or levels are reloaded.
They are written to disk by the existing save flow, including checkpoints; calling `complete`
does not save the game by itself. Dying and loading the last checkpoint restores the facts
from that save, discarding later changes. A new game starts with no completed facts.
Use ordinary Lua locals for temporary state that should reset when the script is recreated.

Restore the world from these facts during the first `update` tick, when mechanism lookups
are available. Marking a fact does not automatically change mechanisms or replay their events.
Existing catacombs and graveyard scripts import their older treasure-based progress flags;
older saves without a `progress` field start with an empty set of facts.

## Requiring shared modules

Shared script modules (e.g. `data/scripts/cutscene.lua`, `data/scripts/enemies/vectorial2.lua`) are pulled in with
`require`, using the module's path relative to the repository root and without the `.lua` extension:

```lua
local cutscene = require "data/scripts/cutscene"
```

`require` is served through a custom `package.searchers` entry that resolves modules the same way every other
asset is resolved: loose files on disk in development builds, and the packed `data.pak` archive in shipping
builds. There is no separate Lua module search path (`package.path` is not consulted), so paths must always be
written out in full, exactly as they appear elsewhere in the codebase.


# The Level Script API

## `addCollisionRect`

Adds a collision rectangle that triggers when the player intersects.

|Parameter Position|Type|Description|
|-|-|-|
|1|int|x position relative to where the object has been placed|
|2|int|y position relative to where the object has been placed|
|3|int|Collision rect width|
|4|int|Collision rect height|
|return|int|Identifier of the collision rectangle|


## `addSensorRectCallback`

Adds a callback when the player intersects with a specified sensor rectangle.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Identifier of the sensor rect|


## `isMechanismEnabled`

Checks if a given mechanism is enabled.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|string|Mechanism group (optional)|


## `setMechanismEnabled`

Sets a mechanism to be enabled or disabled based on the search pattern.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Search pattern (regular expression)|
|2|bool|Enabled flag|


## `toggle`

Toggles the enabled state of a mechanism.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|string|Group name (optional)|


## `writeLuaNodeProperty`

Writes a property of another Lua node based on the provided parameters.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|string|property key|
|3|string|property value|


## `setLuaNodeVisible`

Sets the visibility of a specified mechanism.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|bool|Visible flag|


## `setLuaNodeActive`

Enables or disables the body of a Lua node.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|bool|Active flag|


## `addPlayerSkill`

Adds a skill to the player (as specified in `constants.lua`).

|Parameter Position|Type|Description|
|-|-|-|
|1|int|Skill to add|


## `removePlayerSkill`

Removes a skill from the player (as specified in `constants.lua`).

|Parameter Position|Type|Description|
|-|-|-|
|1|int|Skill to remove|


## `addAchievement`

Marks an achievement as earned for the current player.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Achievement identifier (as defined in `data/config/achievements.json`)|


## `hasAchievement`

Returns whether the player has already earned a given achievement.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Achievement identifier (as defined in `data/config/achievements.json`)|
|return|bool|`true` if the achievement has been earned|


## `addTreasure`

Marks a treasure as collected for the current player.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Treasure identifier (as defined in `data/config/treasures.json`)|


## `hasTreasure`

Returns whether the player has already collected a given treasure.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Treasure identifier (as defined in `data/config/treasures.json`)|
|return|bool|`true` if the treasure has been collected|


## `inventoryAdd`

Adds an item to the player's inventory.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Inventory item identifier|


## `inventoryRemove`

Removes an item from the player's inventory.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Inventory item identifier|


## `inventoryHas`

Returns whether the player currently carries a given inventory item.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Inventory item identifier|
|return|bool|`true` if the item is present|


## `addPlayerHealth`

Increases the player's current health.

|Parameter Position|Type|Description|
|-|-|-|
|1|int|Amount of health to add|


## `addPlayerHealthMax`

Increases the player's maximum health.

|Parameter Position|Type|Description|
|-|-|-|
|1|int|Amount to add to the maximum|


## `giveWeaponBow`

Equips a bow as the player's active weapon. Takes no parameters.


## `giveWeaponGun`

Equips a gun as the player's active weapon. Takes no parameters.


## `giveWeaponSword`

Equips a sword as the player's active weapon. Takes no parameters.


## `isPlayerIntersectingSensorRect`

Returns whether the player is currently inside a named sensor rectangle.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Sensor rect object identifier|
|return|bool|`true` if the player intersects the sensor rect|


## `isMechanismVisible`

Returns whether a mechanism is currently visible.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|string|Mechanism group (optional)|
|return|bool|`true` if the first matching mechanism is visible|


## `setMechanismVisible`

Shows or hides all mechanisms matching the search pattern.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|bool|Visible flag|
|3|string|Mechanism group (optional)|


## `flashScreen`

Flashes the whole screen in a given colour, at full strength on the triggering
frame and then eased out.

This is not a screen transition. `ScreenTransition` sets
`Display::ScreenTransition`, which forces the player into an idle pose for as
long as it runs, so a short flash would snap him out of a run mid-stride.

|Parameter Position|Type|Description|
|-|-|-|
|1|number|Red, 0-255|
|2|number|Green, 0-255|
|3|number|Blue, 0-255|
|4|number|Peak opacity, 0-1|
|5|number|Seconds the flash needs to fade out|

```lua
flashScreen(255, 244, 214, 0.55, 0.45)
```


## `flashMechanism`

Triggers a colour flash on all matching `RingShaderLayer` mechanisms.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|float|Red component (0.0–1.0)|
|3|float|Green component (0.0–1.0)|
|4|float|Blue component (0.0–1.0)|
|5|float|Fade-out duration in seconds|


## `strikeThunderMechanism`

Fires one lightning strike on all matching `Weather` mechanisms that are thunderstorms, instead of
waiting for the storm's own silence phase to elapse. The flash is snapped to full rather than ramped
in over the fifth of a second the ambient strikes take, so a scripted strike reads as a crack rather
than a swell.

The strike is only seen on an *enabled* mechanism: `Weather::draw` and `Weather::update` both return
early while it is disabled, so the flash would neither be drawn nor decay. Enable the storm first.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|string|Thunder sample to play (optional, `nil` picks one at random)|
|3|float|Thunder sample volume (optional, defaults to the object's `sound_volume`)|
|4|string|Mechanism group (optional)|

The named sample has to be one of the weather object's configured `sounds` — those are the ones that
were preloaded. Naming anything else logs a warning and falls back to a random pick. Name one when a
scripted moment has to land a particular way; the samples differ by a lot in loudness, so a random
pick is not interchangeable with a chosen one.

```lua
setMechanismEnabled("thunderstorm", true, "weather")
strikeThunderMechanism("thunderstorm", "weather_thunder_02.ogg", 1.0, "weather")

-- or leave the choice to the storm
strikeThunderMechanism("thunderstorm", nil, 1.0, "weather")
```

The thunder follows the flash by the weather object's `thunder_delay_s`, which is `0` by default so
the two land together. Set it on the object when the strike should read as distant.


## `getMechanismRect`

Returns the bounding rectangle of the first mechanism matching the search pattern, or `nil` if none is found.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|string|Mechanism group (optional)|
|return|table or nil|Table with fields `x`, `y`, `width`, `height` in world pixels|


## `getMechanismProperty`

Reads a named runtime property from the first mechanism matching the search pattern, or `nil` if
nothing matches or the mechanism does not expose that property.

Use this to derive script state from a mechanism that already persists it, instead of remembering
the same fact separately in the level script. A mechanism restores its own state from the save game
before the level script starts, so a script that reacts to a state change in `mechanismEvent` can
reproduce the same result on load by querying the mechanism.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Mechanism search pattern (regular expression)|
|2|string|Mechanism group|
|3|string|Property name|
|return|bool, number, string or nil|Property value, or `nil` when unavailable|

The group is the **tmx layer name** the mechanism lives on, for example `treasure_chests`. This is
not always the same string as the group id that `mechanismEvent` reports for the same mechanism,
which is `treasurechests` for a treasure chest. A group that does not match a layer name silently
yields `nil`.

Mechanisms opt in individually, so only the properties listed here are available:

|Mechanism|Group|Property|Type|Description|
|-|-|-|-|-|
|`TreasureChest`|`treasure_chests`|`open`|bool|`true` once the chest has been opened, including while the opening animation runs|

```lua
-- the chest restores its own open state, so the texts that describe it are derived from the chest
if (getMechanismProperty("locked_box", "treasure_chests", "open")) then
   setMechanismEnabled("locked_message", false, "dialogues")
   setMechanismEnabled("locked_box_interaction_help", false, "interaction_help")
end
```

To expose a property on another mechanism, override `GameMechanism::getProperty` and return the
value for the property names it supports.


## `getCameraCenter`

Returns the current camera center in world pixel coordinates.

|Parameter Position|Type|Description|
|-|-|-|
|return|table|Table with fields `x` and `y`|


## `getRestingCameraCenter`

Returns the camera center normal tracking would eventually settle on for the player's current
position, in world pixel coordinates. Normal camera tracking only closes a fraction of the distance
to this point every frame, so a player who has been standing still for a while can look perfectly
at rest while the camera is still several pixels short of it - a gap `getCameraCenter` would return
as-is. Use this instead of `getCameraCenter` when a scripted camera path needs to return to "where
the player actually rests", e.g. before calling `unlock_camera`, so handing tracking back to the
engine doesn't produce a small visible correction.

|Parameter Position|Type|Description|
|-|-|-|
|return|table|Table with fields `x` and `y`|


## `clampCameraToRoom`

Clamps a camera-center candidate to the sub-room bounds of the room the player is currently in, the
same way normal camera tracking keeps the view inside the room. Use it when building a scripted
`move_camera` target so a camera path never shows content beyond the current room's edge. Returns
the position unchanged when there is no active room boundary to clamp against.

|Parameter Position|Type|Description|
|-|-|-|
|1|float|Candidate camera center x in world pixels|
|2|float|Candidate camera center y in world pixels|
|return|table|Table with fields `x` and `y`, clamped to the current room|


## `setCameraPosition`

Snaps the camera to a fixed world position and stops it from following the player.

|Parameter Position|Type|Description|
|-|-|-|
|1|float|Target x in world pixels|
|2|float|Target y in world pixels|


## `unlockCamera`

Releases a camera position lock set by `setCameraPosition` and resumes player tracking. Takes no parameters.


## `lockPlayerControls`

Disables all player input for a given duration.

|Parameter Position|Type|Description|
|-|-|-|
|1|int|Lock duration in milliseconds|


## `startPlayerHardLanding`

Stuns the player as if they had just landed hard: the hard-landing pose, a camera shake, controller rumble and a grunt. Does nothing while the player is already stunned, so it is safe to call on a landing that may also have been hard on its own. Takes no parameters.


## `setCutsceneActive`

Sets or clears the `CutsceneActive` display flag. While active, spatial dialogue triggers are suppressed and camera panorama behaviour is blocked.

|Parameter Position|Type|Description|
|-|-|-|
|1|bool|`true` to activate cutscene mode, `false` to deactivate|


## `setPlayerVisible`

Shows or hides the player sprite.

|Parameter Position|Type|Description|
|-|-|-|
|1|bool|`true` to show, `false` to hide|


## `setInfoLayerVisible`

Shows or hides the HUD layer.

|Parameter Position|Type|Description|
|-|-|-|
|1|bool|`true` to show, `false` to hide|


## `fadeOut`

Fades the screen to black. The screen stays black until `fadeIn` is called.

|Parameter Position|Type|Description|
|-|-|-|
|1|float|Fade speed — alpha units per second (1.0 = one second for a full fade)|


## `fadeIn`

Fades the screen back in from black.

|Parameter Position|Type|Description|
|-|-|-|
|1|float|Fade speed — alpha units per second|


## `transitionPlayerTo`

Moves the player to a position behind a room fade, as if they had walked into a room there. The fade is the one configured for the room at the target, or for the current room when the target is in none. Room and camera are synced to the target while the screen is black, so the move does not count as walking into a room: no second fade starts and no enter area applies.

Once the player has been moved, `mechanismEvent("player_transition", "", "moved", true)` is called; once the screen has faded back in, `mechanismEvent("player_transition", "", "done", true)`.

|Parameter Position|Type|Description|
|-|-|-|
|1|float|Target x position in pixels|
|2|float|Target y position in pixels|


## `setAmbient`

Sets the ambient light colour for the level.

|Parameter Position|Type|Description|
|-|-|-|
|1|int|Red component (0–255)|
|2|int|Green component (0–255)|
|3|int|Blue component (0–255)|
|4|int|Alpha component (0–255)|


## `setZoomFactor`

Sets the camera zoom multiplier.

|Parameter Position|Type|Description|
|-|-|-|
|1|float|Zoom factor (1.0 = normal)|


## `boom`

Shakes the camera. By default the shake starts at full strength and dies down over its whole duration. A quake that should keep shaking passes a smaller fade out share, which holds the shake at full strength and only lets it die down over that last part of the duration. A shake that is still running is not interrupted, a second call meanwhile is ignored.

|Parameter Position|Type|Description|
|-|-|-|
|1|float|Horizontal share of the shake (0 = none, 1 = full)|
|2|float|Vertical share of the shake (0 = none, 1 = full)|
|3|float|Intensity, a hard landing uses 0.5|
|4|float|Duration in seconds|
|5|float|Optional share of the duration, at its end, over which the shake dies down (default 1.0, the whole duration)|

```lua
-- a short jolt
boom(0.5, 1.0, 0.25, 0.8)

-- a quake: full strength for 2 s, then dying down over the last 0.5 s
boom(0.5, 1.0, 0.25, 2.5, 0.2)
```


## `spawnBubbles`

Releases a cloud of bubbles of all sizes that rise at different speeds and pop once they leave the water. Bubbles spawned outside water pop at once.

|Parameter Position|Type|Description|
|-|-|-|
|1|float|Center x (in px)|
|2|float|Center y (in px)|
|3|int32_t|Number of bubbles|
|4|float|Optional spread: the bubbles appear up to this far from the center (in px, default 24)|
|5|float|Optional duration: most bubbles come out at once, the rest trail off over this many seconds (default 0.3)|

```lua
-- something heavy sinking into the pool
spawnBubbles(1584, 2568, 20)
```


## `playMusic`

Starts music playback with a specified transition and post-playback behaviour.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Music filename or identifier|
|2|int|Transition type — see values below|
|3|int|Transition duration in milliseconds|
|4|int|Post-playback action — see values below|

**Transition type values**

|Value|Constant|Description|
|-|-|-|
|0|`LetCurrentFinish`|Wait for the current track to end before starting the new one|
|1|`Crossfade`|Crossfade between the current and new track over the transition duration|
|2|`ImmediateSwitch`|Switch tracks instantly|
|3|`FadeOutThenNew`|Fade out the current track, then start the new one|

**Post-playback action values**

|Value|Constant|Description|
|-|-|-|
|0|`None`|Stop when the track ends|
|1|`Loop`|Restart the track when it ends|
|2|`PlayNext`|Play the next track in the list|


## `setLevelMusic`

Selects the level music track without starting playback. The engine starts the level music once
level loading has finished, i.e. after `initialize` but before the first `update`, so calling this
from `initialize` picks the track the level starts with. Use `playMusic` to change tracks while the
level is running.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Music filename or identifier|


## `getCheckpoint`

Returns the checkpoint index the player has reached in the current level, or `-1` when no
checkpoint has been reached yet. Takes no parameters.

|Return Value|Type|Description|
|-|-|-|
|1|int|Reached checkpoint index, or -1|


## `addSample`

Loads a sound sample so it can be played later.

Samples are not loaded just because the file sits in the sound directory. A
sample that has not been added is silently skipped by `playSound`, with
`sample not found` in the log. Load a level's own samples from `initialize()`;
samples used across the whole game live in `Audio::initializeSamples` instead.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Audio sample identifier|

```lua
function initialize()
   addSample("owl_eyes_insert.ogg")
end
```


## `playSound`

Plays a one-shot sound effect. The sample must have been loaded with
`addSample` first.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Audio sample identifier|


## `playEventRecording`

Loads and replays a recorded player event stream.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Recording filename (`.dat` extension optional)|


## `nextLevel`

Triggers the transition to the next level. Takes no parameters.


## `createSprite`

Creates a managed cutscene sprite and starts playing an animation on it.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Unique sprite name used in subsequent sprite calls|
|2|string|Path to the animation settings JSON file|
|3|string|Animation identifier as defined in the settings file|
|4|float|Initial x position in world pixels|
|5|float|Initial y position in world pixels|
|6|bool|`true` to loop the animation continuously|


## `destroySprite`

Removes a managed cutscene sprite.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Sprite name passed to `createSprite`|


## `setSpriteAnimation`

Switches the active animation on a managed cutscene sprite.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Sprite name|
|2|string|Animation identifier|
|3|bool|`true` to loop the animation|


## `setSpriteVisible`

Shows or hides a managed cutscene sprite.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Sprite name|
|2|bool|`true` to show, `false` to hide|


## `moveSpriteAtSpeed`

Moves a managed cutscene sprite toward a target position at a constant speed. Fires an event when it arrives.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Sprite name|
|2|float|Target x in world pixels|
|3|float|Target y in world pixels|
|4|float|Speed in pixels per second|
|5|string|Event name forwarded to `onEvent` when the sprite reaches the target|


## `loadCutscene`

Loads a cutscene JSON file and returns its action table for use with the cutscene module (see `data/scripts/cutscene.md`).

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Path to the cutscene JSON file|
|return|table|Array of action tables, one entry per cutscene step|


## `log`

Writes a message to the engine log (stdout). Useful for debugging scripts.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Message to log|


## `tr`

Returns the localised string for the given translation key.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Translation key|
|return|string|Localised string|


## `showDialogue`

Shows a modal dialogue. Accepts either a TMX object name or one or more inline page tables.

**TMX lookup** — finds the `Dialogue` mechanism matching `name` in the `dialogues` layer and shows it. All content and colors come from the TMX object.

|Parameter Position|Type|Description|
|-|-|-|
|1|string|Dialogue object name (regular expression)|

```lua
showDialogue("npc_intro")
```

**Inline pages** — each argument is a table describing one page. Pages are shown in order.

|Parameter Position|Type|Description|
|-|-|-|
|1..n|table|One table per page (see fields below)|

|Table Field|Type|Default|Description|
|-|-|-|-|
|`message`|string|`""`|Text to display. Supports `<br>` for line breaks and `<player>` for the player name.|
|`text_color`|string|`"#e8dbf3ff"`|Text color as `#AARRGGBB` hex.|
|`bg_color`|string|`"#2f0c4bff"`|Background color as `#AARRGGBB` hex.|
|`animate`|bool|`true`|Reveal text character by character.|
|`animate_speed`|number|`30.0`|Characters revealed per second when `animate` is `true`.|
|`x_px`|number|—|Horizontal position in world pixels. Requires `y_px`.|
|`y_px`|number|—|Vertical position in world pixels. Requires `x_px`.|
|`avatar`|string|—|Path to a speaker image shown outside the box, e.g. `"data/avatars/adam.png"`.|
|`avatar_side`|string|`"left"`|Which edge of the box the avatar is overlaid on. Either `"left"` or `"right"`.|
|`avatar_offset_x_px`|number|`0`|Horizontal shift of the avatar from its default spot in the box's top corner, positive moves it right.|
|`avatar_offset_y_px`|number|`0`|Vertical shift of the avatar from its default spot in the box's top corner, positive moves it down.|
|`speaker_name`|string|—|Name of the speaker, shown on a plate below the box on the avatar's side. Supports `<player>` for the player name.|
|`speaker_name_color`|string|text color|Color of the name as `#AARRGGBB` hex. The upper half of the letters is drawn in a paler tone of it.|
|`speaker_plate_color`|string|`"#ff626262"`|Color of the plate behind the name as `#AARRGGBB` hex. The plate appears darker than this color.|

```lua
-- single page
showDialogue({message = "The door is sealed."})

-- single page with custom colors
showDialogue({
   message    = "Warning: the bridge is unstable.",
   text_color = "#ff4444ff",
   bg_color   = "#1a0000ff",
})

-- multi-page sequence
showDialogue(
   {message = "You found the ancient key."},
   {message = "It opens the chamber to the north.", animate = false}
)

-- page at a fixed screen position
showDialogue({message = "Over here!", x_px = 640, y_px = 180})

-- page with a speaker avatar overlaid on the right edge of the box
showDialogue({message = "Over here!", avatar = "data/avatars/adam.png", avatar_side = "right"})

-- tall avatar that stands on the box's bottom edge and sticks out past its right edge
showDialogue({message = "Trust me.", avatar = "data/avatars/adam.png", avatar_side = "right", avatar_offset_x_px = 24, avatar_offset_y_px = -64})

-- page with the speaker's name on a green plate
showDialogue({message = "Psst!", avatar = "data/avatars/adam.png", speaker_name = "Adam", speaker_name_color = "#ff30d54b", speaker_plate_color = "#ff02740e"})
```

The name and plate colors that match each speaker avatar are listed with the [dialogue mechanism](../level_design/mechanisms.md).


