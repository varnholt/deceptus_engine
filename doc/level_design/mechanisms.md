# Mechanisms

The next thing you might want to do is to either add mechanisms to your level or add enemies. With respect to the workflow, both is fine. So you can either jump to the _Enemies_ paragraph or keep reading about mechanisms.

All mechanisms in the game are hard-coded. That means that the only way to change their basic design or behavior by altering the C++ code of the game.

All mechanisms, unless explicitly stated otherwise, use a rectangle object as their basis. This rectangle can either be assigned a particular object type or it can be put into an dedicated object group. Each mechanism description contains a table that contains the values above.

If you put all objects into a separate object group, you can adjust their z index altogether by changing the z index of the object group. If you prefer to put all your mechanisms inside shared object groups, you'll have to set the z index per object.

&nbsp;

---

## Blocking Rects

A blocking rectangle is a textured or untextured (invisible) rectangle the player cannot pass through while it is enabled.
The idea is that there are barriers in a level that are controlled by a Lever mechanism, by a Sensor Rect mechanism, or by the level's script.
Once disabled, the barrier is no longer effective and the player can pass through.
Like most mechanisms, blocking rectangle are created by just drawing a rectangle into its corresponding layer or by assigning the right object type.
The dimensions and position of the blocking area are controlled by the size of the rectangle.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`BlockingRect`|
|Object Group|`blocking_rects`|


### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The object's z index|
|texture|string|Path to the color texture to draw (the default is empty/invisible).|
|normal|string|Path to the normal texture to draw (the default is empty/invisible).|
|collapse_when_disabled|bool|When the rect is disabled after it has been on screen, its texture breaks into tile-sized pieces that fall and fade out instead of vanishing at once. A rect disabled before it was ever drawn, e.g. while a save state is applied, is simply gone. Defaults to `false`.|
|collapse_layers|string|Comma separated names of tile layers, e.g. `sinkhole_ground,sinkhole_grass`. When the rect collapses, the tiles of these layers whose top left corner lies inside the rect fall away instead of the texture. Tiles on the same spot in different layers fall together. Animated tiles and parallax layers are not supported. Defaults to empty.|
|collapse_extend_up_px|int|Also collapses the `collapse_layers` tiles this many pixels above the rect, e.g. `24` for grass that sticks out of the ground above the collision. Defaults to `0`.|
|casts_shadow|bool|Whether the rect blocks the light like solid ground. Set it to `false` for barriers the light should pass, e.g. one under water. Defaults to `true`.|
|texture_offset_y_px|int|Draws the texture this many pixels below the rectangle's top, negative values draw it higher, e.g. `-24` for grass that sticks out of the ground above the collision. The collapse pieces follow it. Defaults to `0`.|
|enabled|bool|Whether or not the blocking rect is currently active. Disabled blocking rects do not impede the player. Defaults to `true`.|

&nbsp;

&nbsp;

---

## Bouncers

Bouncers allow the player to jump very high or bounce him far into the direction the bouncer points to. At the moment only bouncers pointing up are supported.

Bouncers use the `tilesets/bumper.png` texture inside your level directory.


### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Bouncer`|
|Object Group|`bouncers`|


### Object Properties

|Property|Type|Description|
|-|-|-|
|width|float|The width of the bouncer should be set to `24.0` for horizontally aligned bouncers.|
|height|float|The height of the bouncer should be set to `5.0` for horizontally aligned bouncers.|
|z|int|The object's z index|
|force|float|The force value used to bounce the player, default is 0.6f|


---

&nbsp;

&nbsp;

---


## Bubble Cubes

Bubble Cubes serve as a solid platform the player can land on and jump off again. However, once the player contact to the Bubble Cube ends, it pops and only respawns after a couple of seconds.

The rectangle object's dimensions (including margin) are 3 x 2 tiles so it makes sense to adjust your rectangle accordingly.

![](images/bubble_cubes.png)

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`BubbleCube`|
|Object Group|`bubble_cubes`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|animation_offset_s|float|An offset for the bubble animation (in seconds), so they're not in sync. The default value is `0s`.|
|pop_time_respawn_s|float|The time elapsed until the bubble respawns (the default is `3s`).|
|move_down_velocity|float|Controls the movement velocity when the player is standing on the bubble (the default is `0.5`).|
|move_up_velocity|float|Controls the movement velocity (back up) when the player is no longer standing on the bubble (the default is `0.5`).|
|maximum_contact_duration_s|float|If configured, bubbles will pop after the given duration is elapsed (the default is `undefined`).|
|z|int|The object's z index|

---

&nbsp;

&nbsp;

---


## Button Rects

A button rectangle is an invisible rectangle that emits a button press event which a button is pressed. The event name is "pressed".

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`ButtonRect`|
|Object Group|`button_rects`|


### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The object's z index|
|button|string|The name of the button (`a`, `b`, `x`, `y`). The default is `b`.

---

&nbsp;

&nbsp;

---



## Collapsing Platforms

Collapsing Platforms behave similar to Bubble Cubes. As soon as the player steps onto them, they start shaking for a while, then they collapse.
A little later, they respawn.

In order to place Collapsing Platforms in your level, create an object layer called `collapsing_platforms`.
In there, just place a rectangle where you'd like to position your Collapsing Platform. Make sure that the rectangle height is one tile and its width a multiple of n tiles.

![](images/mechanism_collapsing_platforms_1.png)
![](images/mechanism_collapsing_platforms_2.png)

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`CollapsingPlatform`|
|Object Group|`collapsing_platforms`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|time_to_collapse_s|float|The time in seconds it takes for a platform to collapse (the default is 1.0s).|
|collapse_once_touched|bool|If `true`, the countdown keeps running once the player has stepped on the platform, so it collapses behind a player who runs on instead of resetting when they leave (the default is `false`).|
|destruction_speed|float|A factor for the destruction play speed (the default is 30.0).|
|fall_speed|float|A factor for the fall speed of the blocks (the default is 6.0).|
|time_to_respawn_s|float|The time in seconds it takes for a collapsing platform to respawn (the default is 4.0s).|
|fade_in_duration_s|float|The time in seconds it takes for a respawning platform to fade in (the default is 1.0s).|
|z|int|The object's z index|

---

&nbsp;

&nbsp;

---



## Controller Help

When you're designing tutorial levels that should introduce the user to the basic game controls, it makes sense to visualize those controls inside the level.
E.g. when the player has to press a certain button to open a door etc. the related button could be indicated.

You do so by creating a layer called `controller_help` and inserting rectangles in there for those areas where help should be shown.

![](images/mechanism_controller_help_settings.png)

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`ControllerHelp`|
|Object Group|`controller_help`|

### Object Properties


|Property|Type|Description|
|-|-|-|
|keys|string|A semicolon delimited string that lists the key/button combinations to be shown|
|z|int|The object's z index|

### Available Keys

||0|1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|
|-|-|-|-|-|-|-|-|-|-|-|-|-|-|-|-|-|
|0|`key_esc`|`key_1`|`key_2`|`key_3`|`key_4`|`key_5`|`key_6`|`key_7`|`key_8`|`key_9`|`key_minus`|`key_equals`|`key_backspace`||||`
|1|`key_tab`|`key_q`|`key_w`|`key_e`|`key_r`|`key_t`|`key_y`|`key_u`|`key_i`|`key_o`|`key_p`|`key_bracket_l`|`key_bracket_r`||||`
|2|`key_caps`|`key_a`|`key_s`|`key_d`|`key_f`|`key_g`|`key_h`|`key_j`|`key_k`|`key_l`|`key_semicolon`|`key_apostrophe`|`key_return`||||`
|3|`key_shift`|`key_0`|`key_z`|`key_x`|`key_c`|`key_v`|`key_b`|`key_n`|`key_m`|`key_comma`|`key_period`|`key_question`|`key_backslash`||||`
|4|`key_ctrl`|`key_win`|`key_alt`|`key_space`|`key_list`|||||`key_cursor_l`|`key_cursor_u`|`key_cursor_d`|`key_cursor_r`||||`
|5|`bt_a`|`bt_b`|`bt_x`|`bt_y`|`bt_list`|`bt_menu`|`bt_rt`|`bt_lt`|`bt_lb`|`bt_rb`|||||||`
|6|`dpad_u`|`dpad_d`|`dpad_l`|`dpad_r`|`bt_u`|`bt_d`|`bt_l`|`bt_r`|`bt_1`|`bt_2`|`bt_3`|`bt_4`|`bt_5`|`bt_6`|`bt_7`|`bt_8`|`
|7|`bt_r_u`|`bt_r_d`|`bt_r_l`|`bt_r_r`|`bt_r_u_d`|`bt_r_l_r`|`dpad_empty`|`bt_0`|`bt_9`|`bt_10`|`bt_11`|`bt_12`|`bt_13`|`bt_14`|`bt_15`|`bt_16`|`
|8|`bt_l_u`|`bt_l_d`|`bt_l_l`|`bt_l_r`|`bt_l_u_d`|`bt_l_l_r`|||||||||||`

Depending on whether a keyboard or a game controller is connected, the buttons below will be mapped as follows:

|Key|Button|
|-|-|
|`key_cursor_u`|`dpad_u`|
|`key_cursor_d`|`dpad_d`|
|`key_cursor_l`|`dpad_l`|
|`key_cursor_r`|`dpad_r`|
|`key_return`|`bt_a`|
|`key_escape`|`bt_b`|

---

&nbsp;

&nbsp;

---


## Conveyor Belts

When Adam jumps onto a conveyor belt, he moves along the conveyor belt either to the left or to the right.

The belts have a height of half a tile, their width should be a multiple of 24px.

Conveyor belts use the `tilesets/cbelt.png` texture inside your level directory.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`ConveyorBelt`|
|Object Group|`conveyorbelts`|

### Object Properties

Now change the object's default properties below:
|Property|Type|Description|
|-|-|-|
|Width|float|The width of the belt should be a multiple of `24.0`.|
|Height|float|The height of the belt should be set to `12.0`.|
|z|int|The object's z index|
|velocity|float|Negative values make the player move to the left, positive values move him to the right. Good values are probably something like `-0.6` and `0.6`.|


---

&nbsp;

&nbsp;

---


## Crushers

As the name promises, Crushers can crush Adam. They consist of a bunch of spikes connected to a heavy weight that moves to one direction with high velocity and then retracts again.

![](images/mechanism_crushers.png)


### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Crusher`|
|Object Group|`crushers`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|alignment|string|Direction of the Crusher (valid values are '`up`', '`down`', '`left`', '`right`')|
|z|int|The object's z index|
|idle_time_s|float|Amount of seconds to sleep between cycles, default is 3s|
|shake|bool|Whether or not the crusher should make the camera shake, default is true|
|time_offset_s|float|Time offset in seconds to have a time delta between two crushers, default is 0|
|travel_px|float|How far the blade extracts in pixels, default is 48. Raise it to let a crusher reach the floor below it.|
|chain|bool|Hang the blade from a chain of links that follows it down instead of a stretched pusher. Only for crushers pointing `down`, default is false|

---

&nbsp;

&nbsp;

---


## Damage Rects

Damage rects will give the player a configured amount of damage on intersection.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`DamageRect`|
|Object Group|`damage_rect`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|damage|int|The amount of damage to be given to the player (the default is 100).|

---


&nbsp;

&nbsp;

---


## Death Blocks

Death Blocks are spiky boxes that move back and forth along a given line. Depending on your tilesheet the direction of the Death Block's rails is either horizontal, vertical, but can actually be any arbitrary angle.

![](images/mechanism_death_block.png)

Since you draw the 'rails' of the Death Blocks just to a background layer, this mechanism only requires you to create a polyline object.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`DeathBlock`|
|Object Group|`death_blocks`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|mode|string|Defines how the death block behaves.  `always_on` keeps the spikes extended, `interval` alternates between extended and retracted states, and `rotate` moves the block along its rails.  Default is `always_on`.|
|time_on|float|Duration in seconds that the spikes stay extended when the block is in `interval` mode (default is `0.2`).|
|time_off|float|Duration in seconds that the spikes stay retracted when the block is in `interval` mode (default is `2.0`).|
|time_offset|float|Offset in seconds to start the on/off cycle relative to other death blocks (default is `0.0`).|
|damage|int|Amount of damage inflicted on the player on contact (default is `100`).|
|velocity|float|Movement speed factor for death blocks that move along rails (default is `50.0`).|

---

&nbsp;

&nbsp;

---

## Destructible Blocking Rects

Destructible Blocking Rects work like ordinary blocking rectangles but can be broken after taking enough damage.  Initially the rect acts as a solid barrier that prevents the player from passing.  Each time the rect is hit by the player’s weapon (or another damage source) it plays a flashing "hit" effect and its remaining hit‑points are reduced.  Once its hit‑points drop to zero, the rect plays a destruction animation and disappears, allowing the player to move through.

To place a destructible blocking rect in your level, draw a rectangle in an object layer called `destructible_blocking_rects` or assign the `DestructibleBlockingRect` object type to your rectangle.  Internally the collision area is fixed at 48×96 pixels, whereas the destruction animation may be larger.  The `right_aligned` property selects whether the collision area is aligned to the left or right of the texture and also determines which row of the sprite sheet to use.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`DestructibleBlockingRect`|
|Object Group|`destructible_blocking_rects`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The object’s z‑index.|
|texture|string|Path to the sprite sheet used for the block. The default is `data/sprites/wooden_planks.png`.|
|frame_width|int|Width (in pixels) of a single animation frame. Defaults to `150`.|
|frame_height|int|Height (in pixels) of a single animation frame. Defaults to `163`.|
|frame_count|int|Number of frames in the destruction animation. Defaults to `50`.|
|right_aligned|bool|Set to `true` if the mechanism should be right-aligned. For right-aligned mechanisms, the 2nd row in the sprite sheet is used. Defaults to `false`.|
|max_damage|int|How much damage the block can withstand before being destroyed. Defaults to `30`.|
|animation_speed|float|Speed of the destruction animation in frames per second. Defaults to `40.0`.|
|hit_sound|string|Filename of the sound sample played when the block is hit. Defaults to `mechanism_destructible_blocking_rect_damage_1.wav`.|
|destroy_sound|string|Filename of the sound sample played when the block is destroyed. Defaults to `mechanism_destructible_blocking_rect_destroyed_1.wav`.|

&nbsp;

&nbsp;

---


## Dialogues

The Deceptus Engine can display message boxes which are shown when the player is inside a defined area and presses a button to activate the message box.
This is usually the `up` button of your keyboard or dpad.

![](images/mechanism_dialogs_ingame.png)

The message boxes can vary in color and can contain multiple messages.
In the future they might be extended so they can alter in location, color and animation.

In order to introduce a message box, you create a rectangle object that defines the area where a message box is shown when activated.

![](images/mechanism_dialogs_tiled.png)

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Dialogue`|
|Object Group|`dialogues`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|01|string|The first message to show|
|02|string|The second message to show|
|03|string|The third message to show|
|..|...|...|
|nn|string|The nth message to show, you get the idea...|
|nn_x_px|int|The x offset of the message box on the screen (optional). `nn` is the number of the message the offset refers to. The screen dimensions are `640` x `360`.|
|nn_y_px|int|The y offset of the message box on the screen (optional). `nn` is the number of the message the offset refers to. The screen dimensions are `640` x `360`.|
|nn_text_color|color|The text color of the message box; if not set, the color previously set will be used. `nn` is the number of the message the text color refers to.|
|nn_background_color|color|The background color of the message box; if not set, the previously set background color will be reused. `nn` is the number of the message the background color refers to.|
|nn_avatar|string|Path to a speaker image shown outside the message box, e.g. `data/avatars/adam.png`; if not set, the previously set avatar will be reused, an empty string removes it. `nn` is the number of the message the avatar refers to.|
|nn_avatar_side|string|Which edge of the message box the avatar is overlaid on, either `left` or `right`; if not set, the previously set side will be reused. Default is `left`. `nn` is the number of the message the avatar side refers to.|
|nn_avatar_offset_x_px|int|Horizontal shift of the avatar from its default spot in the box's top corner, positive moves it right; if not set, the previously set offset will be reused. Default is `0`. `nn` is the number of the message the offset refers to.|
|nn_avatar_offset_y_px|int|Vertical shift of the avatar from its default spot in the box's top corner, positive moves it down; if not set, the previously set offset will be reused. Default is `0`. `nn` is the number of the message the offset refers to.|
|nn_speaker_name|string|Name of the speaker, shown on a plate below the message box on the avatar's side; if not set, the previously set name will be reused, an empty string removes it. `nn` is the number of the message the name refers to.|
|nn_speaker_name_color|color|The color of the name, the upper half of its letters is drawn in a paler tone of it; if not set, the previously set color will be reused. Default is the text color. `nn` is the number of the message the color refers to.|
|nn_speaker_plate_color|color|The color of the plate behind the name, it appears darker than the color given here; if not set, the previously set color will be reused. Default is a neutral gray. `nn` is the number of the message the color refers to.|
|open_automatically|bool|The dialogue open just on collision with the player, no button needs to be pressed. Default is `false`.|
|show_delay_ms|int|An optional activation delay for the message box a (in milliseconds, undefined by default).|
|pause_game|bool|Whether or not to pause the game when the dialogue is shown. Default is `true`.|
|open_on_intersect|bool|You can make a dialogue only open from a lua script by setting `open_on_intersect` to `false`. Default is `true`.|

These are the settings that match the design of the speaker avatars:

|Avatar|Speaker Name Color|Speaker Plate Color|Avatar Offset|
|-|-|-|-|
|`data/avatars/prisoner05.png`|`#ff30d54b`|`#ff02740e`|none|
|`data/avatars/prisoner64.png`|`#ff30d54b`|`#ff02740e`|none|
|`data/avatars/shadow.png`|`#ffb7cfff`|`#ff143296`|`nn_avatar_offset_x_px` = `12` on the right side, `-12` on the left side, so that the sword sticks out of the box|

Moreover, you can use the tags below inside your dialogue strings and speaker names:

|Keyword|Description|
|-|-|
|`<br>`|Add a line break|
|`<player>`|Insert the name of the player|

---

&nbsp;

&nbsp;

---


## Doors

Doors are not to be confused with 'Portals'. While the latter teleport you from one place to another, doors serve the purpose of a gate that allows you to move from one room to another.

Doors can have keys assigned the player has to find inside your level (in form of extras). Once the player picks up the corresponding extra, the door may be opened.

![](images/mechanism_doors.png)

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Door`|
|Object Group|`doors`|

### Object Properties



|Property|Type|Description|
|-|-|-|
|z|int|The object's z index|
|open|bool|Defines the initial state of the door (default is `false`).|
|item_required|string|If defined, the door can only be opened when the player has the corresponding key. For that reason an extra must be added that has the name of the key. Maps that still use the former name `key` keep working.|
|texture|string|A path to a static door texture that is drawn in closed state.|
|sample_open|string|A filename of a sample that is played when the door is opened.|
|sample_close|string|A filenname of a sample that is played when the door is closed.|
|animation_open|string|Name of the 'door open animation' that is configured inside the file `door_animations.json`.|
|animation_close|string|Name of the 'close open animation' that is configured inside the file `door_animations.json`.|
|key_animation|string|Name of the key insertion animation defined in `door_animations.json` (optional).|
|can_be_closed|bool|Whether or not the door can be closed after being opened. If not specified, the door will only open and stay open.|
---

&nbsp;

&nbsp;


---

## Enemy Wall

A rectangle wall that, when placed anywhere in the level, will block enemies from passing through. The player, however, is not blocked by an Enemy Wall.
The Enemy Wall is represented by a rectangle object in Tiled.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`EnemyWall`|
|Object Group|`enemy_walls`|


### Object Properties

|Property|Type|Description|
|-|-|-|
|enabled|bool|Whether or not the wall is enabled|

&nbsp;

&nbsp;

---




## Extras

Extras are nothing but generic string attributes that are passed to the player. I.e., you define a rectangle inside your level, and when the player intersects with that rectangle, the extra is passed to the player. Extras can be keys for doors, or upgrades for players. While doors are able to simply check whether a player has a certain extra, upgrades (such as weapons or power-ups), are usually passed to the player in the `level.lua` script.   
Inside the lua script, the power-up logic is defined. Below is an example of an extra called 'sword' being evaluated and then passed to the player:

```lua
function playerReceivedExtra(extra)
   -- enable all blocking rects once player picked up diving suit
   if (extra == "sword") then
      giveWeaponSword()
   end
end
```


### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Extra`|
|Object Group|`extras`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The layer's z index|
|active|bool|Whether or not the extra is active when the level starts (default is `true`). Inactive extras do not show up until activated via script.|
|spawn_required|bool|When set to `true` the extra will not appear until a spawn effect is triggered (default is `false`).|
|requires_button_press|bool|If `true` the player must press the action button to collect the extra; otherwise the extra is picked up automatically when touched (default is `false`).|
|texture|string|Path to a static texture that represents the extra. If an `animation_main_0` is defined as described below, the same texture dimensions are applied as used by the animation.|
|texture_rect_x|int|X offset of the sub‑rectangle within the texture, if only part of the texture should be drawn (default is `0`).|
|texture_rect_y|int|Y offset of the sub‑rectangle within the texture (default is `0`).|
|texture_rect_width|int|Width of the sub‑rectangle within the texture (default is `0`, meaning the full width).|
|texture_rect_height|int|Height of the sub‑rectangle within the texture (default is `0`, meaning the full height).|
|sample|string|Name of an audio file that is played when the extra is picked up (optional).|
|health_max_add|int|Makes the extra a health upgrade such as a heart: on pickup the player's maximum health grows by this many quarter hearts and health is refilled. Such an extra goes neither to the inventory nor to the treasures (default is `0`, a regular extra).|
|animation_spawn|string|Name of the animation played once when the extra spawns (only relevant when `spawn_required` is `true`). The animation cycle is defined inside the file `extra_animations.json`.|
|animation_pickup|string|Name of the animation shown when the extra is picked up. The animation cycle is defined inside the file `extra_animations.json`.|
|animation_main_0 to animation_main_99|string|Names of the animation cycles shown when the extra is not picked up yet. The animation cycles are defined inside the file `extra_animations.json`. By allowing multiple cycles here, you can introduce a bit of variety instead of cycling the same idle animation over and over again.|
|sine_amplitude_px|float|Amplitude of a sine wave applied to the extra's Y position in pixels (default is `0`, meaning no movement). Works correctly for extras spawned by treasure chests.|
|sine_frequency|float|Frequency of the sine wave in Hz (default is `0`). Only has an effect when `sine_amplitude_px` is also set.|


&nbsp;

&nbsp;

---


## Fans

Fans work just like fans from the real world, however they are _slightly_
stronger than in the real world. So, depending on where they are pointing to,
they can make Adam fly or serve as an impassable obstacle.

Fans are defined solely by rectangle objects. To create a fan, draw a
rectangle in an object layer named `fans` or assign the object type `Fan`.
The dimensions of the rectangle define the active area of the fan. Unlike
the previous implementation, there is no tile layer for the direction of the
air flow; instead, each fan rectangle has a `direction` property indicating
which way the air flows. Valid values are `up`, `down`, `left` or `right`
(the default is `up`). All fans within one rectangle work together as one
unit. So when defining the rectangles make sure they nicely overlap with
the area where you want the airflow. You can achieve that by using the
`ALT`‑key inside Tiled.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Fan`|
|Object Group|`fans`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The object's z index|
|speed|float|The speed value typically ranges from [`0..1`]; `1.0` is the default.|
|direction|string|The direction of the airflow. Valid values are `up`, `down`, `left`, or `right`; the default is `up`.|

![](images/mechanism_fans.png)


---

&nbsp;

&nbsp;

---


## Fireflies

Well. Fireflies should be glowing on their own. What's been implemented here is rather a bunch of flies flying around a lantern in an 8 shape. So it's a terrible name choice for this mechanism. Let's hope that nobody really notices / cares.

In order to add the Fireflies effect to your level, create an object layer called `fireflies`.
In there, just place a rectangle where you'd like to position and scale the effect. To make the effect more convincing, it might be a good idea to place a `fireflies` layer in front, and another one behind the lantern. 

![](images/mechanism_fireflies.png)

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Fireflies`|
|Object Group|`fireflies`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|animation_speed|float|This setting controls the sprite animation speed. The default is 3.0.|
|scale_horizontal_max|float|This is the maximum scale an 8 shape can have in horizontal direction. The default is 1.0, anything above will exceed the rectangle width.|
|scale_horizontal_min|float|This is the minimum scale an 8 shape can have in horizontal direction. The default is 1.0, very small values will make the movement look like a horizontal line.|
|scale_vertical_max|float|This is the maximum scale an 8 shape can have in vertical direction. The default is 1.0, anything above will exceed the rectangle height.|
|scale_vertical_min|float|This is the minimum scale an 8 shape can have in vertical direction. The default is 1.0, very small values will make the movement look like a vertical line.|
|speed_max|float|This is them maximum speed a single firefly can have. The default is a random value between 1 and 2.|
|speed_min|float|This is them minimum speed a single firefly can have. The default is 1.|
|count|int|This controls the amount of fireflies to be drawn. The default is 1.|
|z|int|The object's z index|

---

&nbsp;

&nbsp;

---




## Footstep Surfaces

The samples the player's footsteps are made of depend on the surface they walk on. Most levels only walk on one surface; that one is named in the level's `level.json`:

```json
{
  "filename": "data/level-graveyard/graveyard.tmx",
  "startposition": [34, 71],
  "footstep_surface": "grass"
}
```

Where a level mixes surfaces, this mechanism overrides the level's surface for one region. There is no need to cover the whole level, only the exceptions; everything outside falls back to the level's surface and, when the level does not name one, to the `default_surface` from `data/config/footsteps.json`.

The surface is looked up at the point where the player touches the ground, so a rectangle only has to cover the ground itself and not the full height of the player. Where rectangles overlap, the first one in the object group wins.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`FootstepSurface`|
|Object Group|`footstep_surfaces`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|surface|string|The surface identifier from `data/config/footsteps.json`. A rectangle without this property plays no footsteps at all inside its bounds, so always set it.|
|enabled|bool|Whether the region is active. Disabled regions are skipped and the level's surface applies. The default is `true`.|

### The surface definitions

The surfaces themselves live in `data/config/footsteps.json`:

```json
{
  "default_surface": "stone",
  "surfaces": [
    {
      "surface": "grass",
      "volume": 0.4,
      "left": ["player_footstep_grass_l_0.ogg", "player_footstep_grass_l_1.ogg"],
      "right": ["player_footstep_grass_r_0.ogg", "player_footstep_grass_r_1.ogg"]
    }
  ]
}
```

|Key|Type|Description|
|-|-|-|
|default_surface|string|The surface used for levels that do not name one.|
|surface|string|The identifier a level or a footstep surface rectangle refers to.|
|volume|float|The volume the samples of this surface are played at.|
|left|string[]|Samples to pick from for the left foot. One is chosen at random on every step, so a surface can have as many variations as you like; a single entry always plays the same sample.|
|right|string[]|The same for the right foot.|

The engine alternates between the two lists so the steps keep their left-right rhythm, and picks a random entry within the list so the same sample is not repeated over and over.

&nbsp;

---




## Interaction Help

|Method|Value|
|-|-|
|Object Type|`InteractionHelp`|
|Object Group|`interaction_help`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The object's z index|
|text_0|string|Text to show next to the 1st controller button.|
|text_1|string|Text to show next to the 2nd controller button (optional).|
|button_0|string|1st button icon to show (same identifiers as used in 'Controller Help' mechanism). The default is 'dpad_u'.|
|button_1|string|2nd button icon to show (optional).|
|condition_0|string|Shows the 1st row only while the condition is met (optional). See 'Conditions' below.|
|condition_1|string|Shows the 2nd row only while the condition is met (optional).|
|offset_x_px|int|An offset in x (in px) for where the animation will be shown. The default is 0.|
|offset_y_px|int|An offset in y (in px) for where the animation will be shown. The default is 0.|
|animation|string|Animation cycle to show. The hide animation will be the same animation, just reversed.|

### Conditions

A condition is a list of requirements separated by commas, and all of them have to be met. A requirement is one of these:

|Requirement|Description|
|-|-|
|`mechanism:<group>/<name>`|The named mechanism can be used right now. For a `Lever` that means its handle is in place, for an `Extra` that it has not been picked up yet.|
|`item:<name>`|The player carries that inventory item.|

A `!` in front of a requirement inverts it. So a lever that needs a handle can show both of its prompts from one hint object:

|Property|Value|
|-|-|
|text_0|`Examine`|
|condition_0|`!mechanism:levers/my_lever`|
|text_1|`Operate`|
|button_1|`key_return`|
|condition_1|`mechanism:levers/my_lever`|

Two more examples:

|Value|Meaning|
|-|-|
|`mechanism:extras/my_handle`|While that extra is still lying there to be taken|
|`item:handle,!item:key`|While the player carries the handle but not the key|

A row whose condition is not met is not drawn, and the rows below it move up, so `condition_1` can be used without leaving a gap. When no row is left, the hint stays silent and the animation does not play either - that is the case a level script used to handle by disabling the whole hint object.

Only mechanisms that offer an interaction can be used in a requirement. At the moment those are `Lever` and `Extra`. Names are looked up once when the level is loaded, and a requirement that refers to an unknown group, an unknown object or a mechanism without an interaction is written to the log and never met. To offer an interaction on another mechanism, implement `InteractionInterface` and report when the player could act on it.

---

&nbsp;

&nbsp;

---


## Lasers

Lasers follow the same concept as fans and are based on a combination of tiles and objects. Since the tileset allows rather complex laser shapes including mirror tiles, the object layer is used so you can group your laser tiles to one coherent 'unit'.

So the first thing you do is to place all your laser tiles inside a tile layer called `lasers` and then create a rectangle object that covers all the laser tiles that belong together (to one laser group).

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Laser`|
|Object Group|`lasers`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The object's z index|
|off_time|int|The duration in milliseconds that the laser remains in its 'off' state (default is `0`).|
|on_time|int|The duration in milliseconds that the laser remains in its 'on' state (default is `0`).|

![](images/mechanism_lasers.png)

### Moving Lasers

To make lasers a little more interesting, there's also the option to make them movable. For that purpose, you can define a polygon inside your lasers layer that defines the movement path.
All you need to do is to give your laser object a name, and then reference that object in your polygon's properties.

|Property|Type|Description|
|-|-|-|
|reference_id|string|The object name of the rectangle that groups your laser tiles.|
|movement_speed|float|A speed factor applied to the laser’s movement along its path (default is `0.2`).|
|move_offset_s|float|Optional time offset in seconds before the laser starts moving along its path.|
|easing_function|string|Optional name of an easing function applied to the movement interpolation (e.g. `linear`, `easeInOutQuad`). If unspecified, linear interpolation is used.|
|easing_subdivision_count|int|When an easing function is specified, the number of subdivisions used to approximate the easing curve (default is `10`).|
|z|int|The object's z index|

---

&nbsp;

&nbsp;

---


## Level Transitions

Level Transitions connect two levels. They have no visualization. When the player enters the rectangle, the screen fades out, the level that is left behind is written to the save state, the target level is loaded, and the screen fades back in.

Since the state of the level you leave is stored, all its serialized mechanisms are in the same state as you left them when you come back later.

Use these to build the connections between your levels, such as a tunnel that leads out of the catacombs and into the graveyard.

The target level is addressed by the path of its description json, which must also be listed in `data/config/levels.json`. If it is not listed there, the transition logs an error and does nothing.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`LevelTransition`|
|Object Group|`level_transitions`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|level|string|The path of the target level's description json, e.g. `data/level-graveyard/level.json`. This is required; without it the transition does nothing.|
|spawn_position_x_px|int|The player's x spawn position inside the target level, in pixels. When omitted, the target level's own start position is used.|
|spawn_position_y_px|int|The player's y spawn position inside the target level, in pixels. When omitted, the target level's own start position is used.|
|z|int|The object's z index|

Both `spawn_position_x_px` and `spawn_position_y_px` must be given together; if only one of them is set, both are ignored and the target level's start position is used instead.

The spawn position takes precedence over the target level's start position as well as over any checkpoint the player reached in that level before. Checkpoints are stored per level, so returning to a level you already played does not drag a checkpoint from another level along.

### Choosing the spawn position

The spawn position is the player's position in pixels, following the same convention as a level's `startposition`: for a tile position, `x = tile_x * 24 + 10` and `y = tile_y * 24 + 15`.

**Do not place the spawn position inside the target level's own transition rectangle.** Transitions fire when the player enters the rectangle, and a player who spawns inside one counts as entering it, which sends them straight back where they came from. Leave at least a tile of air between the spawn position and the rectangle that leads back.

### Example

The catacombs side of a tunnel, sending the player to the graveyard's own start position:

```xml
<objectgroup id="194" name="level_transitions" visible="0">
 <object id="18261" name="to_graveyard" x="745" y="1632" width="48" height="96">
  <properties>
   <property name="level" value="data/level-graveyard/level.json"/>
  </properties>
 </object>
</objectgroup>
```

The graveyard side of the same tunnel, putting the player back next to the tunnel mouth rather than at the catacombs' start position:

```xml
<objectgroup id="24" name="level_transitions" visible="0">
 <object id="37" name="to_catacombs" x="696" y="1632" width="48" height="96">
  <properties>
   <property name="level" value="data/level-catacombs/level.json"/>
   <property name="spawn_position_x_px" type="int" value="706"/>
   <property name="spawn_position_y_px" type="int" value="1719"/>
  </properties>
 </object>
</objectgroup>
```

---

&nbsp;

&nbsp;

---


## Levers

Levers! One of the most important mechanisms. In short, they do what levers do: They switch things on and off. Levers can be used to enable and disable the functionality of these mechanisms:
- Conveyor Belts
- Doors
- Fans
- Lasers
- On/Off Blocks
- Platforms
- Rotating Blades
- Spikes
- Spike Blocks

While you draw your lever objects as 3x2 tile rectangles, a connection between another mechanism and the lever is created by adding an object group `switchable_objects`; in there you draw a rectangle that covers both the object(s) that should be switched on and off as well as the lever.

![](images/mechanism_levers.png)

In the screenshot above the fans will go off once the lever is activated.

The properties below apply for the object inside the `levers` object group.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Lever`|
|Object Group|`levers`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|enabled|bool|Defines the initial state of the lever which is either enabled or disabled|
|z|int|The object's z index|
|target_id|string|An optional name of the object controlled by this lever. This can be used if you don't to use the 'switchable_objects' approach.|
|target_ids|string|An semicolon separated list of object names for objects that are controlled by this lever. This can be used if you don't to use the 'switchable_objects' approach.|
|serialized|bool|If set to `true`, the lever’s state is saved and restored when the level is reloaded (default is `false`). That includes whether its handle has been inserted.|
|handle_available|bool|Whether the lever’s handle is initially available (default is `true`). When set to `false`, the player must bring a 'handle' item to attach before the lever can be used.|

### Events

When `handle_available` is set to `false`, the lever emits the following event once the player successfully inserts the handle:

|Event|Group|Value|Description|
|-|-|-|-|
|`handle_inserted`|`levers`|`"true"`|Fired when the player uses a `handle` inventory item while standing at the lever. The handle is consumed. Use this in `mechanismEvent` to hide any "lever is missing" dialogues or interaction hints.|

Example handler in your level's Lua script:

```lua
function mechanismEvent(object_id, group_id, event_name, value)
   if (object_id == "my_lever" and event_name == "handle_inserted") then
      setMechanismEnabled("my_lever_dialogue", false, "dialogues")
      setMechanismEnabled("my_lever_help", false, "interaction_help")
   end
end
```

An interaction hint does not need that second line: give it a `condition_0` of `!mechanism:levers/my_lever` and a `condition_1` of `mechanism:levers/my_lever`, and it swaps its own rows when the handle goes in. See [Interaction Help](#interaction-help).

---

&nbsp;

&nbsp;

---


## Moveable Objects

At the moment this object type should rather be called 'Moveable Box' since their (rectangular) shape and texture is hardcoded. However, that might change in the future.

Anyhow, Moveable Objects are objects the player can push from one position to another just by walking against it. This way Adam might be able to climb obstacles, block enemies, etc.

The way to create a moveable object, create a rectangle as usual. So far the sprite set supports 24x24px and 48x48px boxes. Depending on the size of your rectangle object, the right texture is selected.

![](images/mechanism_movable_objects.png)

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`MoveableObject`|
|Object Group|`moveable_objects`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|friction|float|Friction of the moveable object, default is 0.0f.|
|density|float|Density of the moveable object, default is 1.0f.|
|gravity_scale|float|Gravity scale of the moveable object, default is 1.0f.|
|z|int|The layer's z index|
|serialized|bool|If set to `true`, the box's position is saved and restored when the level is reloaded (default is `true`). Set it to `false` for boxes that should always start from their position in the level.|
|texture|string|Path to an image to draw instead of the default box, e.g. `data/level-graveyard/headstone.png`. The whole image is drawn at the object's position, so size the object to match it (default is empty, the default box).|


---

&nbsp;

&nbsp;

---

## Box Collider

If you need to stop your Moveable Objects at some location in your level, e.g. to avoid gameplay deadlocks, you can place a 'Box Collider'. 

This is a box Moveable Objects will collide with, the player doesn't.


### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`BoxCollider`|
|Object Group|`box_colliders`|

### Object Properties

This object does not have any properties. It does not contain any draw or update code. It is just a static (invisible) box.

---

&nbsp;

&nbsp;

---

## Moving Platform

Moving platforms follow a path inside your level. They can act as elevators or transport the player across hazards. The platform uses textures from `tilesets/platforms.png` and is animated for visual variety. Each platform’s width is given in tiles (`platform_width_tl`), and the height is fixed at half a tile (12 px).

![Moving platforms screenshot](images/mechanism_moving_platforms.png)

To set up a moving platform:

1. Draw the rail graphics in any background tile layer as decoration.
2. Create an object layer named `moving_platforms`. On this layer, add a polyline object that traces the path the platform should follow. Set its type to `MovingPlatform` or leave it in the `moving_platforms` layer.
3. In the object’s properties, set `platform_width_tl` to the number of tiles that define the platform’s width (each tile is 24 px). The default is 4 tiles. You can also specify `interpolation_time` (a value between 0 and 1) to choose where along the path the platform starts. A `z` property controls the drawing order and defaults to 10.

When the level loads, the engine registers the `MovingPlatform` type to the `moving_platforms` layer. It reads the polyline path and spawns a kinematic body that moves along this path according to the specified width and height. You can link the platform’s enabled state to other mechanisms via the event system.

### Object Type / Object Group

| Method      | Value                 |
|------------|-----------------------|
| Object Type| `MovingPlatform`      |
| Object Group | `moving_platforms` |

### Object Properties

| Property            | Type  | Description |
|--------------------|------|-------------|
| `platform_width_tl` | int  | Width of the platform in tiles (24 px per tile). Default is 4 tiles. |
| `interpolation_time`| float | Optional value between 0 and 1 that sets the starting position along the path. |
| `z`                 | int   | Z‑index for rendering order. Defaults to 10. |

---

&nbsp;

&nbsp;

---



## On/Off Blocks

On/Off Blocks are basically the friendly version of the Spike Block. When you switch it on, it's just a solid block that could be placed as a barrier, ladder, etc.
When you switch it off, it just disappears and the player does no longer collide with them.

To create an On/Off Block, just create a rectangle object of 1x1 tiles for each block.

![](images/mechanism_on_off_block_1.png)

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`OnOffBlock`|
|Object Group|`on_off_blocks`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The layer's z index|
|enabled|bool|The default enabled state (default is `true`)|
|mode|string|The Spike Block's mode, either '`interval`' or '`lever`' (default is '`lever`')|
|time_on_ms|int|When mode is '`interval`', the time the Spike Block is extracted, given in ms (default is 4000ms)|
|time_off_ms|int|When mode is '`interval`', the time the Spike Block is retracted, given in ms (default is 3000ms)|
|inverted|bool|If set to `true`, the block’s on/off behavior is inverted so that the block is transparent during the on phase and solid during the off phase (default is `false`).|

---

&nbsp;

&nbsp;

---


## One-Way Walls

When making the decision to build a platform game engine on top of a realistic physics system such as Box2D, the need to have one-way walls is - from the software developer perspective - the greatest imaginable pain in the ass. Anyway, they're implemented. You are welcome.

If you ever played any Mario title in your life, you will know what a one-way wall is. The concept is very simple: The player jumps up, the player passes through the wall. The player starts falling down again, the wall becomes solid.

Like the `level` tile layer, there's also a layer for tiles with one-way behavior. It is called `level_solid_onesided`. When designing the shape of these tiles in Tiled's 'Tile Collision Editor', they should be defined as boxes with a height of 1px and a width of 24px:

![](images/mechanism_one_way_walls_tile_collision_editor.png)

So once all the tile shapes are set up, they can be drawn into the tile layer. When that's done, it is possible to debug the generated physics shapes in the game by pressing `F1`.

![](images/mechanism_one_way_walls_in_game.png)

While the player moves through the one-way walls by pressing the jump key / button, it is possible to drop from a one-way wall by pressing jump together with the down key / button.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`n/a`|
|Object Group|`level_solid_onesided`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The layer's z index|

---

&nbsp;

&nbsp;

---


## Portals

Portals can teleport Adam from one location to another. For that reason, they give you a lot of freedom in your level design possibilities since you can have a coherent level, even though your individual rooms are distributed all over the map.

When the player enters a portal, a transition animation - like a fade-out/fade-in - is played so the viewer has no idea of what is happening behind the curtains.

In order to create portals, first create a tile layer called `portals` where you place your portal tiles. Then, in an object layer, also called `portals`, you draw a polyline from the center of one portal to another. Now they are linked and the player can go back and forth between them. The first position of the polyline is the entrace, the 2nd position is the exit. Therefore, an exit also be an entrace to another portal. If you only draw a single polyline between two portals, it's just a simple two-way mechanism.

![](images/mechanism_portals.png)

In the screenshot above, Adam enters at the top left, exits at the bottom right, and when he enters again, teleports to the top right.

---

&nbsp;

&nbsp;

---



## Post Processing

A post processing mechanism applies a full screen shader to the rendered frame. Where a Shader Quad draws a shader inside its own rectangle, this one processes the picture the game has already drawn, so it is the mechanism to use for effects that colour, distort or filter the whole screen: a Game Boy look, a chromatic aberration, a glitch, a heat haze, a nightmare tint.

Unlike every other mechanism it does not draw anything itself. It hands its shader to the post processing stage, which runs after the level has been composited.

Three fragment shaders ship with the engine and can be used as a starting point: `data/shaders/gameboy.frag`, `data/shaders/rgb_split.frag` and `data/shaders/glitch.frag`.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`PostProcessing`|
|Object Group|`post_processing`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|fragment_shader|string|The relative path to your fragment shader. Without a fragment shader the mechanism is skipped.|
|vertex_shader|string|The relative path to your vertex shader (optional).|
|scope|string|`all` processes the whole frame including the HUD and menus (the default), `level` processes only the level so the HUD stays untouched on top.|
|z|int|Used to pick a winner when several post processing mechanisms are enabled at once; the highest one is applied.|
|u_*|any|Any property whose name starts with `u_` is passed to the shader as a uniform of that name. See _Shader uniforms_ below.|

### Enabling the effect

If the object rectangle has a size, it acts as a trigger area: the effect is active while the player is inside it and switches itself off again on the way out. This is the simplest way to make a room feel different without writing a single line of script.

If you draw the rectangle with a width and height of `0`, the mechanism starts disabled and stays under the control of the level script:

```lua
setMechanismEnabled("nightmare_filter", true, "post_processing")
```

### Shader uniforms

Every property starting with `u_` is forwarded to the shader as a uniform, so an arbitrary shader can be driven straight from Tiled without touching the C++ code. The Tiled property type decides the uniform type:

|Tiled type|Becomes|
|-|-|
|float|`float`|
|int|`int`|
|bool|`bool`|
|string with 2, 3 or 4 numbers separated by commas|`vec2`, `vec3`, `vec4`|
|string holding a path to an existing file|`sampler2D` (the file is loaded as a texture)|

On top of that the engine writes the following uniforms whenever a shader declares them. You do not have to configure these, and a shader that does not use one simply ignores it:

|Uniform|Type|Description|
|-|-|-|
|u_texture|sampler2D|The frame being processed.|
|u_time|float|Seconds since the mechanism was created; use this to animate.|
|u_resolution|vec2|The size of the game's pixel grid (`640` x `360`), _not_ the window size. Deriving from this keeps an effect looking the same at every resolution.|
|u_pixel_size|vec2|The size of one game pixel in UV space, i.e. `1.0 / u_resolution`. Multiply by this to express an offset in game pixels.|

A word of warning on resolution: the game renders at an integer multiple of `640` x `360`, so if you work in window pixels your effect will change its look on every monitor. Derive sizes and offsets from `u_resolution` or `u_pixel_size` instead.

### Example

A corrupted room that renders the level in Game Boy colours while leaving the HUD readable:

```xml
<objectgroup name="post_processing">
 <object name="corrupt_zone" x="1000" y="2450" width="600" height="500">
  <properties>
   <property name="fragment_shader" value="data/shaders/gameboy.frag"/>
   <property name="scope" value="level"/>
  </properties>
 </object>
</objectgroup>
```

### Debugging

The debug console (F12) can force an effect regardless of what the level configures, which is handy while authoring a shader:

|Command|Description|
|-|-|
|`postfx <none\|gameboy\|rgbsplit\|glitch>`|Select one of the built-in effects, `none` to switch off.|
|`postfx scope <all\|level>`|Switch the scope of the console-selected effect.|

A console-selected effect overrides the mechanism, so remember to run `postfx none` when you want to see the level's own effect again.

---

&nbsp;

&nbsp;

---



## Ring Shader Quads

A ring shader quad is a shader quad running `data/shaders/ring.frag`, with a C++ side that gives
it behaviour a plain quad does not have. It is used for the ward around the sword in the
catacombs: a band of turbulence that beats, dents where the player leans on it, recoils from a
hit, and expands away across the screen once it is disabled.

It is selected with `customization` = `ring`, which is why it shares the `shader_quads` object
group with ordinary quads while having its own object type and its own properties.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`RingShaderQuad`|
|Object Group|`shader_quads`|

### Size and ring_scale

These two are tied together and neither means much alone. The band sits at a fixed length in the
shader's own coordinates, so its radius on screen is

```
band_radius_px = (14 / 12) * ring_scale * object_width_px
```

Changing the object's size without changing `ring_scale` by the inverse factor moves the ring.
The object also has to be considerably larger than the ring, for two reasons: the band's glow
extends about 20% beyond it and is cut off in a straight line at the object's edge, and the
release expands the band far past its resting size. The shipped values are a 768x768 object with
`ring_scale` 0.052083, giving a 46.7px band with room to expand across the screen.

Everything outside the thin annulus the band occupies is skipped by the shader, so a large object
does not cost a large amount of fill.

### Object Properties

|Property|Type|Description|
|-|-|-|
|customization|string|Must be `ring`. Without it the object is an ordinary shader quad.|
|ring_scale|float|Ring size relative to the object. See the formula above.|
|pixel_size|float|Size of the blocks the ring is quantised into, in pixels. `1` keeps it on the pixel grid; larger values give a coarser look. Do not remove it, `1` is not a no-op.|
|heartbeat_period_s|float|Seconds from one beat to the next.|
|heartbeat_scale|float|Ring size at the peak of a beat. `1.0` disables the beat.|
|heartbeat_second_beat|float|Strength of the weaker second beat, relative to the first. Without it the beat is a metronome rather than a heart.|
|heartbeat_beat_width|float|Standard deviation of one beat, as a fraction of the period. Each beat is a gaussian, so widening it past the offset between the two merges them into one swell.|
|heartbeat_turbulence|float|How much faster the ring churns at the peak of a beat.|
|touch_depth|float|How far the band is pushed in where the player leans on it. Negative bulges it outward instead.|
|touch_width|float|Angular falloff of that dent, in radians.|
|touch_release_s|float|Seconds the dent needs to smooth out once he steps away.|
|push_px|float|How far the whole ring recoils from a hit. Set rather than accumulated, so repeated hits cannot walk the ring off what it is protecting.|
|push_release_s|float|Seconds the ring needs to drift back to its centre. It recovers whether or not the player is still touching it.|
|hit_attack_s|float|Seconds the ring takes to reach its reaction to a hit. Applies to both the dent and the recoil. Near zero it snaps rather than travels.|
|power_down_s|float|Seconds the ring takes to expand away and fade once the mechanism is disabled.|

The usual shader quad properties apply as well: `fragment_shader`, `vertex_shader`, `texture`,
`smooth_texture`, `time_offset_s` and `z`.

`uv_width` and `uv_height` are deliberately not offered here. A ring reads its texture coordinate
as a normalised screen position rather than as a lookup into a texture, so scaling it moves and
stretches the ring instead of doing anything useful.

### Contact

The ring finds the player itself, by testing his rectangle against the band, and derives the exact
angle of contact from that. It needs no sensor rect, and a sensor rect could not provide the angle
anyway. Contact is measured against the resting band radius rather than the beating one: a
boundary that moves with the beat lets a player standing at the edge slide in and out of contact,
and since contact restarts the beat that feeds back into itself.

Nothing about this touches the player. If something has to stop him reaching what the ring
protects, that is a blocking rect's job.

### Disabling

`setMechanismEnabled` with the `shader_quads` group releases the ring: it accelerates outwards
across the screen and thins out as it goes, over `power_down_s`, and then stops drawing. A ring
that has lost its power stops beating and stops answering the player.


## Ropes

The Deceptus Engine is able to connect other objects to ropes attached to mounts. Plain ropes are visual effects; to let the player hold on to a rope, use a grab rope (see 'Grab Ropes' below).

Moreover, ropes have a number of properties to simulate 'wind behavior'. So you can also place them next to open windows out outside areas.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Rope`|
|Object Group|`ropes`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|push_interval_s|float|The interval in seconds between wind gusts that push the rope (a good value is `5.0`).|
|push_duration_s|float|The duration in seconds for which the rope is being pushed by wind (a good value is `1.0`).|
|push_strength|float|The amount of force applied to the rope for each frame during the push duration (a good value is `0.01`).|
|player_impulse|float|The amount the player influences the rope when passing by (`0.018` is a good value; the default is `0.0`).|
|segments|int|The number of segments that make up the rope (fewer segments improve performance; `7` is a good value).|
|damping|float|How quickly the rope calms down once nothing pushes it; higher values settle faster (the default is `0.0`).|
|z|int|The object's z index|

Read more about Ropes in the paragraph 'Ropes with Lights'.

### Grab Ropes

A grab rope is a rope the player can swing on. Jumping into it in mid-air grabs the link closest to the player. The speed he had down the rope is kept: he slides on and the rope's friction brakes him, so falling onto a rope slides him a good way down while just reaching it at the top of a jump barely moves him. Up and down climb along it, left and right swing, and jump lets go with the momentum intact plus a small push towards the side being held. Grab ropes are drawn as polylines like other ropes; set `push_strength` to `0` so wind gusts don't fight the player.

|Method|Value|
|-|-|
|Object Type|`GrabRope`|
|Object Group|`grab_ropes`|

Grab ropes take the same properties as ropes. 20 segments for a rope of about 10 tiles has worked well. Their `damping` defaults to `0.1`, and two more properties set how heavy the rope is and how far the player slides on it:

|Property|Type|Description|
|-|-|-|
|weight|float|How much a metre of rope weighs in kilograms; a heavier rope is harder for the player to fling around (the default is `0.5`).|
|slide_friction|float|How hard the rope brakes a player sliding down it after catching it, in metres per second squared; higher values stop him sooner (the default is `4.0`).|

#### Climbing Speed and Climbing Animation

The climbing speed and the speed of the climbing animation are two separate settings:

- **Climbing speed** is how fast the player moves along the rope: `0.3` metres per second, both up and down. It is the same for every grab rope and is set in code (`climb_speed_up_mps` and `climb_speed_down_mps` in `src/game/player/playerrope.cpp`), not in the level.
- **Animation speed** follows the climbing, not a clock. The climbing animations `player_rope_hang_l` and `player_rope_hang_r` in `data/sprites/animations.json` have a `distance_per_frame` entry: the player shows the next frame each time he has moved that many metres along the rope. When he stops, the animation stops; when he climbs down, it plays backwards. His hands and feet only move while he does.

To make the hands and feet move faster or slower, change `distance_per_frame`: a smaller value plays more frames for the same climb. One full cycle covers `distance_per_frame` times the number of frames; with 8 frames at `0.0408` that is about `0.33` metres of rope, which at the climbing speed above is roughly 7 frames per second.

The `frame_durations` of these two animations are ignored because `distance_per_frame` replaces them. They still have to be in the file, since every animation entry needs them, but changing them has no effect. The same applies to any animation given a `distance_per_frame`.

---

&nbsp;

&nbsp;

---



## Rotating Blades

Rotating Blades are pretty nasty. They're pretty much the same as an angle grinder with a very sharp blade attached to it. So don't run into it while it's rotating - collision means instant death.

![](images/mechanism_rotating_blade.png)

To create a rotating blade object, just create a polyline for its path.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`RotatingBlade`|
|Object Group|`rotating_blades`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The layer's z index|
|enabled|bool|The default enabled state (default is `true`)|
|blade_acceleration|float|The acceleration used for the blade to gain speed (both in rotation and vertical/horizontal movement) when enabled (the default is `0.006`).|
|blade_deceleration|float|The deceleration used for the blade to drop speed (both in rotation and vertical/horizontal movement) when disabled (the default is `0.009`).|
|blade_rotation_speed|float|The value that is applied to the rotation of the blade sprite. The higher, the faster the rotational movement (the default is `400.0`).|
|movement_speed|float|A factor applied to the horizontal/vertical movement of the blade. The higher, the faster the blade moves around (the default is `0.2`).|

---

&nbsp;

&nbsp;

---



## Sensor Rects

Sensor Rectangles work pretty much like a photo sensor. They have no visualization. All they do is enable, disable or toggle another mechanism when the player is either entering or leaving a pre-defined area.

This can come handy when you want to always trigger a switch when the player enters a room or always close a door when the player just walked through it.
So you can build quite complex mechanisms with this while the mechanism itself is very easy to use.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`SensorRect`|
|Object Group|`sensor_rects`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|reference_id|string|The object identifier that the sensor is connected to.|
|event|string|The event that triggers the action. This can either be `on_enter` (default) or `on_leave`. |
|action|string|Whether to `enable`, `disable`, or `toggle` the other reference mechanism. Valid values are `enable` (default), `disable`, `toggle`.|
|z|int|The object's z index|
|observed|bool|Whether or not the sensor rect events are shared with the level's Lua script (default is `false`). When enabled, the mechanism will emit events that can be handled in the `mechanismEvent` function in your level's Lua script.|

### Events

When the `observed` flag is set to `true`, the sensor rect will emit the following event that can be handled in the `mechanismEvent` function in your level's Lua script:

|Event Name|Value|Description|
|-|-|-|
|action|`enable`, `disable`, or `toggle`|Emitted when the sensor is triggered and performs the configured action|

### Example Usage in Lua

When the `observed` flag is enabled, you can handle the sensor rect events in your level's Lua script using the `mechanismEvent` function:

```lua
function mechanismEvent(object_id, group_id, event_name, value)
   -- Log all events for debugging
   log(string.format("object_id: %s, group_id: %s, event_name: %s, value: %s",
         object_id, group_id, event_name, tostring(value)))

   -- Example: Handle when a specific sensor rect triggers an action
   if (object_id == "room_entry_sensor" and event_name == "action") then
      if (value == "enable") then
         log("Sensor triggered - enabling referenced mechanism")
      elseif (value == "disable") then
         log("Sensor triggered - disabling referenced mechanism")
      elseif (value == "toggle") then
         log("Sensor triggered - toggling referenced mechanism")
      end
   end
end
```

---

&nbsp;

&nbsp;

---


## Skill Gates

Skill Gates are solid rectangles that only let Adam pass once he has unlocked a particular skill. They are the tool to
express 'you need the double jump to get in here' without writing a single line of Lua: place the rectangle, name the
skill, done.

The gate keeps checking the player's skill set every frame, so it does not matter how the skill is acquired - a level
script calling `addPlayerSkill`, an Extra that grants it, or the debug console. The moment the skill is there, the
collider disappears and the gate's texture dissolves.

Since unlocked skills are already part of the save state, the gate needs no state of its own; it will be closed or open
again automatically after loading a save game.

To create a Skill Gate, create a rectangle object covering the area that should be blocked.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`SkillGate`|
|Object Group|`skill_gates`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|skill|string|The skill that opens this gate (see the table below). This property is required; if it is missing or misspelled, the gate stays closed and a warning is written to the log|
|inverted|bool|If set to `true`, the gate blocks *while* the skill is unlocked instead of while it is missing (default is `false`)|
|fade_speed|float|Alpha change per second while the gate fades in or out (default is `2.0`, i.e. half a second for a full fade)|
|enabled|bool|The default enabled state; a disabled gate never blocks and can be switched on from Lua (default is `true`)|
|texture|string|Optional texture drawn across the gate rectangle|
|normal|string|Optional normal map for the texture above|
|z|int|The layer's z index|

### Valid Skill Names

|Value|Skill|
|-|-|
|`wall_climb`|Climbing up walls|
|`dash`|Dashing|
|`invulnerable`|Invulnerability|
|`wall_slide`|Sliding down walls in a controlled manner|
|`wall_jump`|Jumping off walls|
|`double_jump`|The second jump in mid-air|
|`crouch`|Crouching, and therefore moving through low passages|
|`swim`|Swimming instead of drowning|

### Notes

- The collider is removed as soon as the skill condition is satisfied, while the texture is still fading out. That is
  intentional - it makes sure Adam is never trapped inside a gate that is in the middle of dissolving.
- A Skill Gate without a `texture` is invisible and acts as a pure collider. That is useful when the level's tile layers
  already draw something at that position.
- Skill Gates are silent by design. If you want to tell the player *why* they cannot pass, place an
  [Interaction Help](#interaction-help) or a [Dialogue](#dialogues) in front of the gate.
- Since the gate can also be toggled from Lua via its object id, the `inverted` property is mostly useful for
  'you were faster before you got heavy' style puzzles.

---

&nbsp;

&nbsp;

---


## Spike Balls

Spike Balls are nasty. They're heavy balls with spikes connected to a chain which move from left to right and back. Adam can either duck or jump to make his way past them, however it requires a little practice to master them.

![](images/mechanism_spike_balls.png)

In order to add Spike Balls to your level, you have to create a rectangle object at the location where the Spike Ball's chain shall be mounted.

It is very important to place that mount high enough, otherwise the ball will crash into the physics representation of your level and the physics engine will go a bit crazy.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`SpikeBall`|
|Object Group|`spike_balls`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The layer's z index|
|push_factor|float|Each time when the spike ball changes direction, it gets a little push. This is the factor for the force that's applied (default is `0.625`).|
|spline_point_count|int|Chain elements are drawn as a spline so they don't look like a bunch of concatenated edges. This defines the number of elements (default is `25`).|
|chain_element_count|int|The amount of chain elements used for the chain. The default is `10` elements.|
|chain_element_distance_m|float|The distance between chain elements, given in metres. The default is `0.3m`.|
|chain_element_width_m|float|The height of a chain element in metres, the default is `0.06m`.|
|chain_element_height_m|float|The width of a chain element in metres, the default is `0.0125m`.|
|audio_update_behavior|string|Determines how often the spike ball’s audio is updated. Valid values are `room_based` (update sound only when the player is in the same room) or `range_based` (update based on distance). The default is `range_based`.|

---

&nbsp;

&nbsp;

---

## Spikes

Sharp spikes moving out of the ground are making Adam's life even harder.  

There are three types of spikes:
- Interval Spikes: extend and retract in 2‑second intervals.
- Trap Spikes: extend upon contact after 250 ms.
- Toggle Spikes: are enabled or disabled using a lever.

In order to place spikes in your level, create an object layer called
`spikes` and draw a rectangle for each spike mechanism.  Each rectangle works like any
other mechanism: you can assign it a `mode` property (`interval`, `trap` or `toggled`)
and configure the timing and speed values via object properties.  

The older workflow of drawing spikes into tile layers (called `toggle_spikes`, `trap_spikes` or
`interval_spikes`) is still supported for legacy levels but is deprecated and will be
removed in a future update.

By default, spikes point upwards.  Use the `orientation` property to point them `up`, `down`, `left` or `right`.

To fine‑tune how long they stay extended or retracted, how quickly they move and how trap spikes behave, adjust the timing and speed properties
- `down_time_ms`, 
- `up_time_ms`, 
- `trap_time_ms`, 
- `speed_up`, 
- `speed_down`, and
- `time_offset_ms` 

If you do not know how levers work, you can read more about that in the description of the
"Lever" mechanism.

![](images/mechanism_spikes.png)

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The layer’s z‑index.|
|mode|string|Specifies the spike behaviour|
| | |`interval` makes the spikes extend and retract in cycles (default is `interval`).|
| | |`trap` makes them extend shortly after the player steps on them.|
| | |`toggled` lets them be controlled via levers.|
|orientation|string|Direction the spikes point: `up`, `down`, `left` or `right` (default is `up`).|
|down_time_ms|int|In interval mode, the time in milliseconds that the spikes remain retracted (default is `2000`).|
|up_time_ms|int|In interval mode, the time in milliseconds that the spikes remain extended (default is `2000`).|
|trap_time_ms|int|In trap mode, the delay in milliseconds between the player touching the spikes and the spikes extending (default is `250`).|
|speed_up|float|Speed factor applied when the spikes extend (default is `35.0`).|
|speed_down|float|Speed factor applied when the spikes retract (default is `35.0`).|
|time_offset_ms|int|Optional time offset in milliseconds to de‑synchronise multiple spike objects (default is `0`).|
|under_water|bool|If set to `true`, an alternative underwater spike sprite is used (default is `false`).|
|enabled|bool|Whether the spikes are initially enabled (default is `true`).|


---

&nbsp;

&nbsp;

---


## Spike Blocks

![](images/mechanism_spike_blocks.png)

Spike Blocks are small, nasty barriers that  - once extracted - the player cannot easily get past. Usually they are placed in groups, such as rows or columns, but they can be positioned in arbitray shapes. They come in two different modes: Either their state is controlled via the Lever Mechanism, or they extract and retract in given intervals. That's the interval mode.

While they are in lever mode without actually being connected to a lever, they are always extracted.

If you need to know how to connect Spike Blocks to a lever, please check the documentation about the Lever Mechanism.

To create a Spike Block, just create a rectangle object of 1x1 tiles for each block.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`SpikeBlock`|
|Object Group|`spike_blocks`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The layer's z index|
|enabled|bool|The default enabled state (default is `true`)|
|mode|string|The Spike Block's mode, either '`interval`' or '`lever`' (default is '`lever`')|
|time_on_ms|int|When mode is '`interval`', the time the Spike Block is extracted, given in ms (default is 4000ms)|
|time_off_ms|int|When mode is '`interval`', the time the Spike Block is retracted, given in ms (default is 3000ms)|

---

&nbsp;

&nbsp;

---


## Text Layers

A Text Layer either renders a given text using either a bitmap or a truetype font.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`TextLayer`|
|Object Group|`text_layers`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The layer's z index|
|text|string|The text to display. Newlines can be added by inserting `<br>` (only for truetype font)|
|bitmap_font_texture|string|The path to the texture of the bitmap font (used for bitmap mode).|
|bitmap_font_map|string|The path to the font map of the bitmap font (used for bitmap mode).|
|truetype_font|string|The path to the truetype font (used for truetype font mode).|
|truetype_font_size|int|The font size to use (used for truetype font mode). The default is 12.|
|truetype_font_color|color|The font color (used for truetype font mode). The default is `#ffffffff`.)

---

&nbsp;

&nbsp;

---


## Treasure Chests

![](images/mechanism_treasure_chest.png)

Treasure chests are a mechanism that can spawn extras when opened. 
For that reason, a treasure chest usually references an identifier of an extra item which is configured to be hidden until activated by the treasure chest.
Further, when the extra is spawned, a 'Spawn Animation' is played which introduces another whole set of configurable properties.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`TreasureChest`|
|Object Group|`treasure_chests`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The layer's z index|
|texture|string|Path to the treasure chest texture (default is `data/sprites/treasure_chest.png`)|
|sample_open|string|Sample that is played when the chest is opened (default is `treasure_chest_open.wav`)|
|sample_locked|string|Sample that is played when the player attempts to open the chest without the required item (optional)|
|spawn_extra|string|The identifier of the extra that's supposed to be spawned when opened (default is an empty string)|
|spawn_offset_x|float|Horizontal offset in px that is added to the spawned extra's own position when it appears (default is `0`)|
|spawn_offset_y|float|Vertical offset in px that is added to the spawned extra's own position when it appears (default is `0`). Negative values move the extra up, which is how the extra is usually lifted out of the chest.|
|item_required|string|The identifier of the item required to open the chest (optional)|
|item_required_consumed|bool|Whether the item given in `item_required` is removed from the player's inventory once the chest has been unlocked (default is `true`). Set this to `false` for a key that is supposed to stay in the inventory and unlock more than one chest.|
|animation_idle_closed|string|The closed idle animation loaded from `data/sprites/treasure_chest_animations.json` (default is "idle")|
|animation_opening|string|The opening animation loaded from `data/sprites/treasure_chest_animations.json` (default is "opening")|
|animation_idle_open|string|The open idle animation loaded from `data/sprites/treasure_chest_animations.json` (default is "open")|
|observed|bool|Whether or not the treasure chest events are shared with the level's Lua script (default is `false`). When enabled, the mechanism will emit events that can be handled in the `mechanismEvent` function in your level's Lua script.|

### Events

When the `observed` flag is set to `true`, the treasure chest will emit the following events that can be handled in the `mechanismEvent` function in your level's Lua script:

|Event Name|Value|Description|
|-|-|-|
|state|`opening`|Emitted when the player interacts with the chest and it begins opening (only when the player has the required item)|
|state|`locked`|Emitted when the player attempts to open the chest without having the required item|
|state|`open`|Emitted when the chest has fully opened and the spawn effect is shown|

These events are only emitted while the level is running. A chest restores its open state from the
save game before the level script starts, so the `open` event does not fire again on load. Any
script state that was set up in reaction to it has to be derived from the chest instead, see below.

### Readable Properties

The chest exposes its state to the level script through `getMechanismProperty`:

|Property|Type|Description|
|-|-|-|
|open|bool|`true` once the chest has been opened, including while the opening animation runs|

```lua
-- reproduce on load what the "open" event did while playing
if (getMechanismProperty("locked_box", "treasure_chests", "open")) then
   setMechanismEnabled("locked_message", false, "dialogues")
end
```

Note the group is the object group `treasure_chests`, not the `treasurechests` group id that
`mechanismEvent` reports.

### Spawn Effect Properties (extension to the Object Properties above)

The spawn effect consists of an orb animation in the center and particles that move towards that orb.

### Example Usage in Lua

When the `observed` flag is enabled, you can handle the treasure chest events in your level's Lua script using the `mechanismEvent` function:

```lua
function mechanismEvent(object_id, group_id, event_name, value)
   -- Log all events for debugging
   log(string.format("object_id: %s, group_id: %s, event_name: %s, value: %s",
         object_id, group_id, event_name, tostring(value)))

   -- Example: Show a message when a specific treasure chest is locked
   if (object_id == "locked_box" and event_name == "state" and value == "locked") then
      showDialogue("locked_message")
   end

   -- Example: Handle when a treasure chest starts opening
   if (event_name == "state" and value == "opening") then
      log("Treasure chest is opening!")
   end

   -- Example: Handle when a treasure chest has fully opened
   if (event_name == "state" and value == "open") then
      log("Treasure chest has opened!")
      -- You could trigger other events here, like spawning enemies or opening doors
   end
end
```

### Spawn Effect Properties (continued)

|Property|Type|Description|
|-|-|-|
|show_duration_s|float|The duration in seconds until the effect is fully faded in, i.e. alpha goes from 0 to 1 (default is 1s)|
|hide_duration_s|float|The duration in seconds until the effect is fully faded out, i.e. alpha goes from 1 to 0 (default is 2s)|
|particle_count|int|The number of particles to be spawned (default is 100)|
|particle_radius|float|The maximum distance in pixels the particles are allowed to spawn away from the center (default is 150px)|
|particle_velocity_min|float|Particles pick a random velocity from a range. This is the minimum value (default is 0.001)|
|particle_velocity_max|float|Particles pick a random velocity from a range. This is the maximum value (default is 0.004)|
|orb_idle_cycle_count|int|The amount of times the orb's idle animation is looped (default is 1)|

---

&nbsp;

&nbsp;

---

## Wind

Wind zones apply a continuous force to the player whenever they are inside the rectangle. This mechanism can be used to simulate gusts of wind or air currents that push the player along a path. On top of that a wind zone can blow animated leaves through the area and play a set of wind samples while the player is nearby.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Wind`|
|Object Group|`wind`|

### Direction and strength

`direction_x` and `direction_y` only describe *where* the wind blows; the vector is normalized when the level is loaded. *How hard* it blows is a separate property, `strength`. That way a wind zone can be re-tuned through a single number, and the same direction drives both the force on the player and the leaves.

|Property|Type|Description|
|-|-|-|
|direction_x|float|Horizontal component of the wind direction. Positive values blow to the right, negative values to the left (default is `0.0`).|
|direction_y|float|Vertical component of the wind direction. Positive values blow upward, negative values downward (default is `0.0`).|
|strength|float|Force multiplier applied along the normalized direction. `0.3` is roughly a third of gravity. Set it to `0.0` for zones that only carry leaves and should not push the player. When the property is absent it falls back to the length of the direction vector, which is how zones authored before `strength` existed behave — those keep applying exactly the force they always did without needing to be edited.|
|z|int|The object's z index (default is `20`, i.e. the player's depth). Pick a value below the solid level layer to have the terrain occlude the leaves, or a high value to draw them in front of everything.|

The size and position of the wind zone are defined by the rectangle you draw.

### Sounds

|Property|Type|Description|
|-|-|-|
|sounds|string|Semicolon separated list of samples in `data/sounds`, e.g. `wind_draft_loop_01.ogg;wind_draft_loop_02.ogg`. A single sample is looped; with more than one, a random sample is played and replaced by another random one as soon as it has played through. Defaults to silence.|
|sound_volume|float|Volume of the samples at close range (default is `1.0`).|
|sound_radius_near_px|float|Distance up to which the samples play at `sound_volume` (default is `200.0`). Measured from the centre of the wind rectangle, so pick at least half the rectangle's size to keep the volume even inside the zone.|
|sound_radius_far_px|float|Distance at which the samples have faded to silence (default is `800.0`).|
|sound_strength_influence|float|How much the **force on the player** follows the loudness of the sample that is currently playing, between `0.0` and `1.0` (default is `0.0`, i.e. constant strength). At `1.0` the force follows the gusts you hear one to one. The loudness is normalized against the sample's own loudest passage.|

The loudness also drives the leaves, through `leaf_sound_influence` below. The two are independent: a zone can push the player constantly while its leaves gust, gust the force while the leaves travel evenly, do both, or neither. Both need at least one entry in `sounds` — with no sample there is no loudness to read and both multipliers stay at `1.0`.

### Leaves

Leaves travel along the wind direction with a sideways wobble, enter on the border the wind blows in from and fade in and out so they do not pop up at the rectangle's edges. A sprite sheet holds the animation frames next to each other in one row; three sheets ship with the engine: `data/sprites/leaves_fall.png`, `leaves_spring.png` and `leaves_winter.png`.

|Property|Type|Description|
|-|-|-|
|leaf_count|int|Number of leaves alive at the same time. `0` (the default) disables the leaves entirely.|
|leaf_texture|string|Sprite sheet to use (default is `data/sprites/leaves_fall.png`).|
|leaf_frame_size_px|int|Width and height of one animation frame; the frame count is derived from the sheet's width (default is `16`).|
|leaf_velocity_px_s|float|Travel speed in pixels per second (default is `60.0`). Randomized per leaf between 60% and 140%.|
|leaf_jitter_amount|float|Sideways drift relative to the travel speed (default is `0.35`). `0.0` makes the leaves travel in a straight line.|
|leaf_jitter_frequency_hz|float|How often a leaf wanders from one side to the other per second (default is `0.8`).|
|leaf_animation_speed|float|Animation frames per second (default is `8.0`).|
|leaf_scale_min|float|Lower bound of the randomized per-leaf scale (default is `1.0`).|
|leaf_scale_max|float|Upper bound of the randomized per-leaf scale (default is `1.0`).|
|leaf_alpha|float|Opacity of the leaf sprites between `0.0` and `1.0` (default is `1.0`).|
|leaf_sound_influence|float|How much the **leaf velocity** follows the loudness of the sample that is currently playing, between `0.0` and `1.0` (default is `0.0`, i.e. constant velocity). At `1.0` the leaves surge and settle with the gusts you hear. Independent of `sound_strength_influence`, so a zone that does not push the player at all can still have its leaves react to the wind.|

Layering two wind zones over the same area gives the wind some depth: a slow, small, dimmed set behind the level layer and a fast, large one in front of it. Give the second zone a `strength` of `0` and no sounds so the force and the audio are not applied twice. A zone drawn in front of the terrain should not reach below the ground, otherwise its leaves drift across the solid tiles.

---

&nbsp;

&nbsp;

---


## Gateway

The Gateway is a mystical portal-like mechanism that activates through a staged animation sequence — including rotating side parts, a shader-based void effect, and an animated eye — and then teleports the player to a linked destination Gateway when they enter it.

Gateways are linked by name: each gateway object is given a Tiled Object Name, and its counterpart references that name via `target_id`. When the player steps into an enabled gateway, a fade transition plays and the player is placed at the destination gateway.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`Gateway`|
|Object Group|`gateways`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|z|int|The object's z index.|
|enabled|bool|Whether the gateway is initially enabled (default is `true`). A disabled gateway shows no activation animation and cannot be used.|
|target_id|string|The Tiled Object Name of the destination gateway. When the player enters this gateway, they are teleported to the gateway with that name.|
|flowfield_reference_id|string|Optional reference to a flow field object whose texture the gateway can update (optional).|
|flowfield_texture|string|Optional path to a texture that replaces the flow field texture when this gateway is activated (optional).|

---

&nbsp;

&nbsp;

---


## Water Damage

Water Damage applies periodic damage to the player while they are submerged in water. Place a rectangle in the `water_damage` layer (or assign the `WaterDamage` object type) to cover any water region where you want submersion to be hazardous.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`WaterDamage`|
|Object Group|`water_damage`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|hurt_interval_ms|int|The interval in milliseconds between damage ticks while the player is submerged.|
|hurt_amount|int|The amount of damage applied each tick.|

---

&nbsp;

&nbsp;

---


## Water Pools

A water pool is a basin whose water level can rise and fall while the game runs. Swimming, the waves and the underwater distortion all follow the level. Water that never moves can stay painted in the `atmosphere` layer as before.

Draw the rectangle from the highest possible water level down to the bottom of the basin. Inside it the pool alone decides whether there is water, so don't paint atmosphere tiles or place a `WaterSurface` there. Don't put a pool directly next to painted water without a wall in between.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`WaterPool`|
|Object Group|`water_pools`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|depth_px|float|Water depth when the level starts, measured from the bottom (default 0, an empty basin).|
|speed_px_per_s|float|How fast the level moves when a script sets it (default 24).|
|color|color|Colour of the water, its alpha is the opacity.|
|damage|int|Damage dealt to the player while they are in the water (default 0).|
|damage_interval_ms|int|Time between two hits (default 500).|
|z|int|Draw order. Keep it below the level layer so that the walls cover the edges of the rectangle.|

The object name is the id that valves and scripts use. The water level is saved with the level. The wave properties of `WaterSurface` (`splash_factor`, `spread`, `clamp_segment_count`, `pixel_ratio`, `gradient_texture` and so on) work on a pool, too. Set `pixel_ratio` to 1 for a pixelated surface, and pick a `gradient_texture` that fits the colour.

A script lets the water rise or fall to a depth:

```lua
setWaterPoolDepth("my_pool", 120)
```

---

&nbsp;

&nbsp;

---


## Water Valves

A water valve lets water flow while it is enabled. Between two pools the water flows until both surfaces are at the same height or the lower basin is full, and none of it gets lost. A wide pool changes more slowly than a narrow one.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`WaterValve`|
|Object Group|`water_valves`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|from|string|Name of the first pool. Leave it empty for an inlet that fills `to`.|
|to|string|Name of the second pool. Leave it empty for a drain that empties `from`.|
|flow_px2_per_s|float|Amount of water per second, as an area in square pixels (default 2000). Divide it by the width of a pool to get the speed of its surface: a pool 200 pixels wide then moves 10 pixels per second. Lower it to let two pools balance more slowly.|
|enabled|bool|Whether the valve is open when the level starts (default false).|
|serialized|bool|If set to `true`, the valve remembers whether it is open when the level is reloaded (default `false`). Use it for valves that only a script opens. A valve with a lever does not need it: set `serialized` on the lever, which then opens or closes the valve again.|

To open a valve with a lever, add the name of the valve to the `target_ids` of the lever. A script opens it like any other mechanism:

```lua
setMechanismEnabled("my_valve", true, "water_valves")
```

---

&nbsp;

&nbsp;

---


## Zoom Rects

Zoom Rects smoothly interpolate the camera's zoom factor based on the player's distance from the rectangle's center. As the player moves through the zone, the zoom is looked up from a configurable radius-to-zoom curve.

### Object Type / Object Group

|Method|Value|
|-|-|
|Object Type|`ZoomRect`|
|Object Group|`zoom_rects`|

### Object Properties

|Property|Type|Description|
|-|-|-|
|values|string|A semicolon-separated list of `radius:zoom_factor` pairs that define the zoom curve. The radius is a normalized value from `0.0` (center) to `1.0` (edge of the rectangle's bounding circle). Example: `"0.0:1.5;0.5:1.2;1.0:1.0"`. The default is `"0.0:1.0;1.0:1.0"` (no zoom change).|
