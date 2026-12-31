# Visualization

## Tile Map Blend Modes

To configure a blend mode, you can choose from the 3 different blend mode types below.
The easiest and most common approach is to go for pre-defined blend modes.
If the predefined blend modes are not sufficient for you, you can define custom ones. 
There are blend modes that use combined color and alpha channels and those that handle them separately.
The latter give you full configuration freedom.

### Pre-defined Blend Modes
|Custom Property|Type|Description|
|-|-|-|
|blend_mode|string|Predefined blend modes: `add`, `alpha`, `multiply`, `min`, `max`, `none`|

### Blend Mode with Combined Color and Alpha Channels
|Custom Property|Type|Description|
|-|-|-|
|source_factor|Blend Factor (string)|Specifies how to compute the source factor for the color and alpha channels.|
|destination_factor|Blend Factor (string)|Specifies how to compute the destination factor for the color and alpha channels.|
|blend_equation|Blend Equation (string)|Specifies how to combine the source and destination colors and alpha.|

### Blend Mode with Separate Color and Alpha Channels
|Custom Property|Type|Description|
|-|-|-|
|color_source_factor|Blend Factor (string)|Specifies how to compute the source factor for the color channels.|
|color_destination_factor|Blend Factor (string)|Specifies how to compute the destination factor for the color channels.|
|color_blend_equation|Blend Equation (string)|Specifies how to combine the source and destination colors.|
|alpha_source_factor|Blend Factor (string)|Specifies how to compute the source factor.|
|alpha_destination_factor|Blend Factor (string)|Specifies how to compute the destination factor.|
|alpha_blend_equation|Blend Equation (string)|Specifies how to combine the source and destination alphas.|

### Blend Factors
|Custom Property|Description|
|-|-|
|zero|(0, 0, 0, 0)|
|one|(1, 1, 1, 1)|
|src_color|(src.r, src.g, src.b, src.a)|
|one_minus_src_color|(1, 1, 1, 1) - (src.r, src.g, src.b, src.a)|
|dst_color|(dst.r, dst.g, dst.b, dst.a)|
|one_minus_dst_color|(1, 1, 1, 1) - (dst.r, dst.g, dst.b, dst.a)|
|src_alpha|	(src.a, src.a, src.a, src.a)|
|one_minus_src_alpha|(1, 1, 1, 1) - (src.a, src.a, src.a, src.a)|
|dst_alpha|(dst.a, dst.a, dst.a, dst.a)|
|one_minus_dst_alpha|(1, 1, 1, 1) - (dst.a, dst.a, dst.a, dst.a)|

### Blend Factors
|Custom Property|Description|
|-|-|
|add|Pixel = Src * SrcFactor + Dst * DstFactor|
|subtract|Pixel = Src * SrcFactor - Dst * DstFactor|
|reverse_subtract|Pixel = Dst * DstFactor - Src * SrcFactor|
|min|Pixel = min(Dst, Src)|
|max|Pixel = max(Dst, Src)|


## Adding Parallax Layers

In order to create the illusion of depth, some time in the 90s Parallax layers were introduced. Those are basically layers in the background that scroll at a different pace than the foreground.

Deceptus supports Parallax layers.<br>
All Parallax layer names must start with `parallax_`.

### Layer offset (recommended)

The preferred way to set a parallax layer's position anchor is via Tiled's built-in layer offset, which corresponds to the `offsetx` / `offsety` attributes in the TMX file. In Tiled you find these in the layer properties panel under "Offset X" and "Offset Y". The engine reads them directly, so no custom property is required.

### Custom properties

Custom properties are all optional. When `offset_x_px` / `offset_y_px` are present they are added on top of the built-in layer offset, so you can use one, the other, or both together.

|Custom Property|Type|Description|
|-|-|-|
|factor_x|float|The horizontal scrolling pace in relation to the foreground [`0..1`]|
|factor_y|float|The vertical scrolling pace in relation to the foreground [`0..1`]|
|offset_x_px|int|An additional x‑offset in pixels added on top of the layer's built-in offset. Useful for fine-tuning without touching the TMX layer offset.|
|offset_y_px|int|An additional y‑offset in pixels added on top of the layer's built-in offset. See `offset_x_px` for details.|
|z|int|As you might want to place something _behind_ your parallax layers, configuring the z index might be useful, too. The default value is `0`.|
|post_lighting|bool|When set to `true`, the layer is drawn after the normal-map lighting pass so dynamic lighting does not render on top of it. Use this for front parallax layers that should appear unaffected by in-game lights (default is `false`).|



## Adding Image Layers

If you want to insert images into your level without being restricted to the 24x24px tile size, you can use Image Layers. In order to do so, you can just create a new 'Image Layer' inside Tiled.

Deceptus supports different blend modes for Image Layers.

They have the properties below:
|Custom Property|Type|Description|
|-|-|-|
|blendmode|string|Valid blend modes are: `alpha`, `multiply`, `add` or `none`. The default is `alpha`.|
|z|int|The z depth of the image layer (default is `0`).|
|use_parallax|bool|When set to `true`, the image layer scrolls at a different speed than the camera. Requires `factor_x` and `factor_y` to be set (default is `false`).|
|factor_x|float|Horizontal parallax scroll factor. `0.0` means the layer does not move horizontally; `1.0` moves with the camera. Only relevant when `use_parallax` is `true`.|
|factor_y|float|Vertical parallax scroll factor. Same scale as `factor_x`. Only relevant when `use_parallax` is `true`.|
|offset_x_px|int|The x position where the layer lines up with the world, in pixels. Only relevant when `use_parallax` is `true`. Careful: unlike parallax _tile_ layers, this is **not** added to the layer's built-in offset, it replaces it as the anchor (see below).|
|offset_y_px|int|The y anchor in pixels. See `offset_x_px`.|
|scroll_x_px_s|float|Drifts the layer's texture horizontally, in pixels per second. Use it for fog banks, cloud bands and anything that should keep moving while the player stands still (default is `0`, meaning no drift).|
|scroll_y_px_s|float|Drifts the layer's texture vertically. Same scale as `scroll_x_px_s`.|
|post_lighting|bool|When set to `true`, the layer is drawn after the normal-map lighting pass so dynamic lighting does not render on top of it. Use this for front parallax layers and overlays that should appear unaffected by in-game lights (default is `false`).|

### Parallax anchor

Where a parallax image layer ends up on screen is decided by two separate things:

- Tiled's built-in layer offset (`offsetx` / `offsety`) places the image itself.
- `offset_x_px` / `offset_y_px` say at which camera position the layer lines up with the world.

```
screen_x = offsetx - (camera_x * factor_x + offset_x_px * (1 - factor_x))
```

So when the camera's left edge sits at `offset_x_px`, the layer is drawn exactly at its `offsetx`.
Give every layer of one backdrop the same anchor: then they all line up with the world at the same
camera position, and the arrangement you see in Tiled is the one you get in the game. A layer with a
different anchor is shifted by a constant amount, so the editor stops telling you the truth. This
differs from parallax _tile_ layers, where `offset_x_px` is added on top of the built-in layer
offset.

### Drifting layers

`scroll_x_px_s` and `scroll_y_px_s` walk the layer's texture underneath the sprite instead of moving
the sprite. That means the layer never runs out of image, and it combines with parallax: the layer
still scrolls with the camera, and drifts on top of that.

Two things to keep in mind:

- **The image must tile.** Its right edge is sampled straight into its left edge, so any mismatch
  shows up as a hard line sliding across the screen. This bites hardest on soft artwork like fog,
  where a single stray column from an export is enough to make a visible seam.
- **Drift is snapped to whole texels.** The level rasterises at its native resolution, so fractional
  offsets would only cost the layer its crisp edges. Slow speeds therefore step rather than glide,
  which is the same quantisation everything else in the game moves at.

When a backdrop is built from several copies of the same image placed side by side, each copy drifts
by the same amount, so they stay continuous as long as the image tiles.


## Info Overlays

Info Overlays are mechanisms that display an image by fading it in and out again. 
You can use this mechanism for instance to display the name of the zone or room a player just entered. 
Usually this mechanism should be activated through a lua script or by setting up a SensorRect mechanism.  

![](images/info_overlay_01.png)

|Custom Property|Type|Description|
|-|-|-|
|z|int|The z depth of your overlay (optional, default is `0`).|
|start_delay_duration|float|The time to wait before starting the fade-in (default is 1.5s).|
|fade_in_duration|float|The fade-in duration (default is 1.5s).|
|show_duration|float|The duration elapsed when the the image is fully visible (default is 3.0s).|
|fade_out_duration|float|The fade-out duration (default is 2.5s).|
|show_once|bool|The value is `true` when the effect should only show once when activated (default is `true`).|
|fullscreen|bool|When set to `true`, the texture is displayed with a full-screen view (default is `true`).|
|texture|string|The path to the texture.|
|texture_rect_x|int|The texture rect's x position in px (0 is the default).|
|texture_rect_y|int|The texture rect's y position in px (0 is the default).|
|texture_rect_width|int|The texture rect's width in px (0 is the default).|
|texture_rect_height|int|The texture rect's height in px (0 is the default).|

The SensorRect setup for an Info Overlay would look like below:

|Custom Property|Value|
|-|-|
|action|`enable`|
|event|`on_enter`|
|reference_id|`zone_1`|


## Static lights

Static lights are probably the simplest 'visual effect' inside the Deceptus Engine. They are basically additive sprites, i.e. the sprites' color information is added on top of the color of your level.

![](images/static_lights.png)

Static lights are added by introducing a new object group starting with `static_lights`.

The individual lights are created as rectangle objects with the parameters below:

|Custom Property|Type|Description|
|-|-|-|
|color|color|Color of the light (optional, the default is white)|
|texture|string|Optional texture used for the light sprite (leave empty to use the default light texture).|
|z|int|The z depth of the light (controls draw order, default is `0`).|
|flicker_intensity|float|If the light should flicker a bit, this controls the flicker intensity (optional, from `0..1`, a good value is `0.5`)|
|flicker_alpha_amount|float|The opacity of your light source (optional, from `0..1`, a good value is `0.7`)|
|flicker_speed|float|How fast to step through the flicker noise function (optional, from `0..100`, a good value is `5`|


## Dynamic Lights

In order to make the games atmosphere more lively, the Deceptus Engine comes with a shader (a program run on your GPU) that implements light sources that cast shadows and illuminate your objects. The latter uses bump maps. Those are texture that describe how your objects reflect light. Shadows are cast based on the collision information that you define in your `level` layer.

The screenshot below shows a dynamic light creating reflection on the wall's bump map and casting shadows:<br>
![](images/dynamic_lights.png)


In order to create a dynamic light source, have an object layer called `lights` inside your level. Into that layer you add rectangle objects. The width and height of that rectangle define the maximum range of your light. However, your actual light behavior is controlled by the custom properties below. They are based on the concept of 'Constant-Linear-Quadratic Falloff'. Yup, you can google that.

|Custom Property|Type|Description|
|-|-|-|
|color|color|The color of your light source (default is white)|
|center_offset_x_px|int|You may adjust the center of your light source using this x-offset (optional)|
|center_offset_y_px|int|You may adjust the center of your light source using this y-offset (optional)|
|texture|string|You can use a texture to give your light source a specific look (optional), <br>Some examples:<br><br>![](images/light_scalemap.png) ![](images/light_star.png) ![](images/light_topdown.png)|


## Playing with Dynamic Lights / Ropes with Lights

Since bump maps are a lot more convincing when light is in motion, the 'Ropes with Lights' mechanism has been implemented. It is not listed under the mechanisms as it does not have any impact on the gameplay; it is just a cosmetic addition.

Ropes with Lights are exactly what the name promises. They are based on the Rope mechanism while the light source is attached to a rope. In order to place them inside your level, create an object group called `ropes_with_light` and place a rectangle object in there.

![](images/mechanism_ropes_with_light.png)

So on top of the Rope properties, there are a few additional ones:

### Rope properties

|Custom Property|Type|Description|
|-|-|-|
|push_interval_s|float|The interval how often the rope is pushed (in seconds, a good value is `5.0`)|
|push_duration_s|float|The duration for how long the rope is pushed (in seconds), a good value is `1.0`|
|push_strength|float|The amount of force to be applied for each frame during the push duration (`0.01` is a good value)|
|segments|int|The amount of segments your rope should have (less is better, `7` is a good value)|
|sprite|int|Selects which lamp sprite to use. Valid values are `1`, `2`, and `3`.|

### Light properties

The light attached to the rope end is fully configurable via the custom properties below. Unlike standalone dynamic lights, the width and height of the rectangle object are **not** used for the light size — use `width_px` and `height_px` instead.

|Custom Property|Type|Description|
|-|-|-|
|color|color|The color of the dynamic light (default is white with alpha `80`)|
|texture|string|Path to the light texture (e.g. `data/light/smooth.png`). Defaults to `data/light/smooth.png`.|
|width_px|int|Width of the light sprite in pixels.|
|height_px|int|Height of the light sprite in pixels.|
|center_offset_x_px|int|Shifts the physical center of the light horizontally relative to the sprite (optional, default is `0`).|
|center_offset_y_px|int|Shifts the physical center of the light vertically relative to the sprite (optional, default is `0`).|


## Atmosphere layers

At the moment the Deceptus Engine supports two different types of atmosphere:
- Air
- Water

If you would like to create an underwater area inside your level, you have to create a new tile layer called `atmosphere`. Now add the file `physics_tiles.tsx` to your level as well as `collision_tiles.png` to your tilesets directory. Then paint areas with water physics using the blue quad. The surface of your water should have the blue gradient.

Once you're done, hide the layer so it's not shown when you run the game.

All layers underneath the level z depth will then be drawn with a little distortion to simulate the refraction of the water.

![](images/atmosphere.png)


## Water Surfaces

When it comes to creating convincing visual effects for water, just relying on animated tiles might not be sufficient as static animations won't not provide any physically credible feedback. What you would expect instead is that there are waves on the water surface where an object hits the water. For instance, you'd want to see ripples around the spot the player entered the water.

The mechanism 'water surface' addresses this. It draws a dynamic water surface which is updated based on collision with the player.

![](images/water_surface_01.png)

To use the water surface mechanism, a layer 'water_surface' needs to be added to your level.
In there, a rectangle of of around 48px height must be added covering the surface area of the water.

|Custom Property|Type|Description|
|-|-|-|
|Name|string|A unique identifier for the water surface; set this if you want to use splash emitters (see paragraph below).|
|z|int|The z index of the mechanism|
|segment_count|int|The number of segments used for the water surface (default is `pixel width / 2`)|
|pixel_ratio|float|If the water surface shall be pixelated, this value should be `> 1.0` (default is `1.0`)|
|clamp_segment_count|int|This clamps the edges of the water surface and 'fades out' the ripple effect towards the left and right side of the rectangle (default is `0`, i.e. no fading out).|
|opacity|int|The opacity of the water surface (ranges from `0..255`, default is `200`).|
|tension|float|Controls the tension of each individual water surface segment (ranges from `0..1`, default is `0.125`).|
|dampening|float|Configures how quickly the ripples shall balance out (ranges from `0..1`, default is `0.125`).|
|spread|float|Configures how much the ripples are spread across the entire water surface (ranges from `0..1`, default is `0.125`).|
|animation_speed|float|Controls the speed of the entire water surface animation (must be `> 0.0`, default is `10.0`).|
|splash_factor|float|Scales the height of the waves (default is `50.0`). If your waves exceed the size of the render texture, you'll know the value you've picked was slightly too big.|
|gradient_texture|string|1D texture of the gradient (default is 'data/sprites/water_surface_gradient.png').|

### Water Splash Emitters

Further, when there's a waterfall, drain, or similar that emits water and thus influences the water surface, a constant wave emitter is required.

![](images/water_surface_02.png)

An emitter is added by creating a new layer called 'water_surface_emitter'.
For each emitter a rectangle is added to that layer. To link water surface and emitter, the water surface `Name` needs to be set in the parent water surface rectangle and referenced in the `reference` property of the emitter.

|Custom Property|Type|Description|
|-|-|-|
|reference|string|This must contain a the reference name of the parent water surface.|
|x_from_px|float|Defines the relative start offset of the splash emitter (default is `0.0`).|
|x_to_px|float|Defines the relative end offset of the splash emitter (default is the width of the rectangle).|
|interval_min_s|float|Defines the minimum emitter interval in seconds (must be `> 0.0` and `< interval_max_s`, default is `0.3s`).|
|interval_max_s|float|Defines the maximum emitter interval in seconds (must be `> 0.0` and `> interval_min_s`, default is `0.6s`).|
|velocity|float|Controls the velocity, i.e. the intensity, of the splash effect (must be `> 0.0`, the default is `2.0`).|
|width_px|float|The width of an individual 'splash' of the emitter (the default is the entire width of the rectangle).|
|count|int|The number of splashes to generate each time the interval is reached (the default is `1`).|


## Shader Quads

Shader Quads are rectangle objects you can place inside your level that will render the output of a shader inside the rectangle's canvas. So far vertex shaders and fragment shaders are supported. Vertex shaders work on a per-vertex basis while fragment shaders are executed for each pixel. In most cases you will probably just want to configure a fragment shader.

To create a Shader Quad, create an object group starting with `shader_quads`. Then define a rectangle object with the custom properties below:

|Custom Property|Type|Description|
|-|-|-|
|z|int|The z depth of your object layer (as always)|
|vertex_shader|string|the relative path to your vertex shader (optional)|
|fragment_shader|string|the relative path to your fragment shader (optional)|
|texture|string|a path to a texture used by the shader|
|smooth_texture|bool|Whether the shader texture should be smoothed (default is `false`).|
|customization|string|Optional customization parameters passed to the shader; use this to send arbitrary values into the shader program.|
|time_offset_s|float|Time offset in seconds; it is used to avoid that shader quads next to each other won't look identical.|
|uv_width|float|UV x coordinate goes from `0` .. `uv_width`; the default value is `1.0`.|
|uv_height|float|UV y coordinate goes from `0` .. `uv_height`; the default value is `1.0`.|

Here's an example of a fragment shader implementing a waterfall:

![](images/shader_quad_example.png)


## Weather

While this document is written, the Deceptus Engine supports only a the weather types 'rain' and 'thunderstorm'. Great. So if you are planning to have any outdoorsy part in your level or a view outside the window that's supposed to have real shitty weather, then create an object group `weather`.


All weather types have the same generic parameters below:

|Custom Property|Type|Description|
|-|-|-|
|z|int|The z depth of your rain layer|
|enabled|bool|Whether the weather effect is initially enabled (default is `true`).|
|limit_effect_to_room|bool|Whether to only show the effect when the player is in the same room that has been assigned to the object. The default is `false`.|
|effect_start_delay_s|float|Whenever the player activates the effect by entering the effect's rectangle (and if required also the effect's room via enabling `limit_effect_to_room`), this delay is applied until the effect is actually enabled. The default delay is 0.|


### Rain
To define a rainy region, set up a rectangle inside your `weather` object layer. The rectangle's name is supposed to start with `rain`.

Rain layers have the custom properties below:

|Custom Property|Type|Description|
|-|-|-|
|collide|bool|Set to true if rain drops should collide with the Box2D world; otherwise they will just fall through. Drops land on the level's collision tiles and on static boxes the player can stand on, such as blocking rects. Sensors, box colliders and moving objects are ignored.|
|drop_count|int|Number of rain drops used inside this layer|
|fall_through_rate|int|Decides how many nth rain drops are passed through to the collision detection. Set to `0` or `1` to make every rain drop colliding, set to `2` to pass every second drop to the collision detection, and so on. This setting is only relevant when `collide` is set to `true`.|
|randomize_range_px|int|Shifts where a drop hits the surface down by a random amount between `0` and `randomize_range_px`, so the splashes are not all lined up on the very same y. The default is `0` which keeps every drop splashing exactly on the surface. This setting is only relevant when `collide` is set to `true`.|
|randomize_offset_px|int|Constant shift in pixels added on top of the randomized hit position. Use a negative value to move the range up so it straddles the surface, e.g. `randomize_range_px` of `4` together with `randomize_offset_px` of `-2` scatters the splashes between 2 pixels above and 1 pixel below the surface. The default is `0`.|
|sound|string|A sample from `data/sounds` that is looped for as long as the rain is active, such as `weather_rain_heavy_loop.ogg`. When the property is omitted, the rain stays silent.|
|sound_volume|float|Volume multiplier for the looped rain sample. The default is `1.0`.|

The rain sample starts when the player enters the rain rectangle (after `effect_start_delay_s` has elapsed and, if enabled, once `limit_effect_to_room` matches) and stops again when the player leaves. Keep in mind that each rain object plays its own loop, so two overlapping rain rectangles will play the sample twice and sound twice as loud. If that becomes an issue, only assign `sound` to one of them.

![](images/weather_rain.png)


For drops that form on a ceiling, fall and splash where you place them, such as water seeping through the stone of a crypt, use [Water Drips](#water-drips) instead.

### Thunderstorm
Usually you want to have your thunderstorm effect in the very back of your layer stack or somewhere in between your parallax layers.
Thunderstorm layers are basically big quads that change their color to white for a short time based on a randomized function.
They work well in combination with rain and will make your scene lively and atmospheric.

To create a thunderstorm region, just create a rectangle starting with the name `thunderstorm` inside your `weather` layer.
Thunderstorms have the custom properties below:

|Custom Property|Type|Description|
|-|-|-|
|thunderstorm_time_s|float|The duration of the lightning phase. The default is `3s`.|
|silence_time_s|float|The duration for everything to be 'quiet', i.e. from one lightning phase to the other (given in seconds). The default is `5s`.|
|sounds|string|A list of samples from `data/sounds`, separated by semicolons, such as `weather_thunder_01.ogg;weather_thunder_02.ogg`. Every time a lightning phase starts, one of them is picked at random, never the same one twice in a row. When the property is omitted, the thunderstorm stays silent.|
|sound_volume|float|Volume multiplier for the picked thunder sample. The default is `1.0`.|
|thunder_delay_s|float|How long the thunder trails its flash, in seconds. The default is `0`, which lands them together.|

By default the thunder is played the moment a lightning phase begins, which is roughly 50-70ms before the flash becomes visible on screen, so both land together. Bear in mind that the samples you pick decide how well this works: a sample whose loudest moment is two seconds in will still be building up while the flash is already over. Pick samples that crack right at the start, or trim the build-up from them.

Set `thunder_delay_s` when you want the storm to feel further away instead. Light outruns sound by roughly 300m for every second of delay, so half a second reads as a strike a few streets over and three seconds as one on the horizon. It applies to every strike in that region, the scripted ones included.

A level script can fire a single strike on demand with `strikeThunderMechanism`, naming the sample and its volume - see `doc/level_scripts/readme.md`. That is how a story beat gets its thunder on cue rather than waiting for the next lightning phase.

![](images/weather_thunderstorm_1.png) &nbsp;&nbsp; ![](images/weather_thunderstorm_2.png)


## Water Drips

Water drips are single drops that form on a ceiling, fall and splash on whatever is below them, like water seeping through the stone of a crypt. They fall and land like rain drops, but they stay where you put them and can be seen from anywhere in the room, not only while the player stands inside their rectangle.

Create an object group called `water_drips`, or use the `WaterDrip` template, and draw a rectangle for every drip. The rectangle spans the drip column: its top edge is where drops form, so put it right under the ceiling, and its bottom edge is where a drop vanishes when it finds nothing to land on. Drops form at a random spot along the top edge, so a narrow rectangle drips from one point and a wide one from many. They land on the level's collision tiles and on static boxes the player can stand on, such as blocking rects.

Every drop goes through the same cycle: it waits, grows on the ceiling, falls, splashes, and starts over at a new spot.

|Custom Property|Type|Description|
|-|-|-|
|z|int|The z depth of your drips. The default is `16`, which is behind the player.|
|enabled|bool|Whether the drips are initially enabled (default is `true`).|
|drop_count|int|Number of drops cycling through the rectangle independently of each other. The default is `1`.|
|interval_min_s|float|Shortest wait, in seconds, between a splash and the next drop forming. The default is `1.0`.|
|interval_max_s|float|Longest wait, in seconds, between a splash and the next drop forming. The default is `3.0`.|
|form_time_s|float|How long, in seconds, a drop grows on the ceiling before it falls. The default is `3.0`.|
|fall_speed_px_per_s|float|How fast a drop falls, in pixels per second. The default is `400`.|
|randomize_range_px|int|Shifts where a drop splashes down by a random amount between `0` and `randomize_range_px`, the same as for rain. Use it when the art in front of the collision is uneven, e.g. a pile of skulls. The default is `0`.|
|randomize_offset_px|int|Constant shift in pixels added on top of the randomized splash position, the same as for rain. The default is `0`.|
|texture|string|A texture with the drop and splash frames. The default is `data/sprites/water_drip.png`. The texture is made of 24 x 24 px cells: the top row holds four frames of the drop growing on the ceiling followed by the falling drop, the bottom row holds five splash frames. The growing frames hang from the top centre of their cell, the falling drop and the splash frames stand on the bottom centre of theirs.|
|sound|string|A sample from `data/sounds` played every time a drop splashes. It is loudest within two tiles of the drip and fades out at twelve tiles. When the property is omitted, the drips stay silent.|
|sound_volume|float|Volume multiplier for the splash sample. The default is `1.0`.|



## Reflections

There are three kinds of reflecting surfaces, each with its own template and object type:

|Object Type|What it is for|What it shows|
|-|-|-|
|`ReflectionPuddle`|Water lying on the ground.|Everything above its upper edge, upside down. Waves move it, and rain drops and the player's steps send rings over it.|
|`ReflectionMirror`|A mirror or polished wall behind the characters.|Only the characters, shifted, on a faint surface with streaks of light.|
|`ReflectionGlassPane`|A window or shop front between the characters and the viewer.|The whole room, faint and shifted, with streaks of light.|

Draw a rectangle, or a polygon for any other outline. The polygon must not have holes or edges that cross each other. The object type decides what the surface is, so the object group can have any name that no other mechanism uses, such as `reflections`.

|Custom Property|Type|Used by|Description|
|-|-|-|-|
|enabled|bool|all|Whether the surface is initially visible (default is `true`).|
|strength|float|all|How strong the reflection is, from `0.0` to `1.0`. The default is `0.75` for a puddle, `0.6` for a mirror and `0.4` for a glass pane.|
|wave_px|float|`ReflectionPuddle`|How far waves push the reflection sideways, in pixels. The default is `1.0`.|
|fade_px|float|`ReflectionPuddle`|The distance below the upper edge at which the reflection has faded out, in pixels. Use `0` for no fading. The default is `64`.|
|squash|float|`ReflectionPuddle`|How much the reflection is flattened, since a puddle is seen from the side. The default is `1.6`.|
|ripples|float|`ReflectionPuddle`|How strongly rain drops and steps bend the reflection. Use `0` for none. The default is `1.0`.|
|offset_x_px, offset_y_px|float|`ReflectionMirror`, `ReflectionGlassPane`|How far the reflection is shifted, in pixels. The default is `16` and `-5` for a mirror, `9` and `-3` for a glass pane.|
|sheen|float|`ReflectionMirror`, `ReflectionGlassPane`|How bright the streaks of light are, from `0.0` to `1.0`. The default is `0.12` for a mirror and `0.16` for a glass pane.|

Put the upper edge of a puddle on the ground or up to 8 pixels below it, otherwise steps do not ripple it. Rain only does when the weather object has `collide` set, and `randomize_range_px` spreads the drops over the depth of the puddle.

Reflections are taken from the finished picture, which has two consequences:

- What is outside the screen cannot be reflected.
- Surfaces are drawn over the finished picture as well, so they also cover foreground art. Do not place them where something stands in front of them.



## Smoke / Fog

Smoke has been added to the Engine to be able to create foggy / smoky atmosphere that looks a little creepy. It might be a good addition to your level wherever you think it is suitable. Smoke is added by creating an object group called `smoke` and adding a rectangle in there that is as big as the area that should be filled with large smoke sprites.

![](images/smoke_1.png)
![](images/smoke_2.png)

|Custom Property|Type|Description|
|-|-|-|
|z|int|The z depth of your layer|
|particle_count|int|The number of particles used for the smoke/fog effect|
|spread_factor|float|The smoke particles rotate around the center of the smoke rectangle. A factor of `1.0` will distribute particles randomly over the entire rectangle. Smaller values reduce the effective area, which is useful for larger particles. The default is `0.66`.|
|velocity|float|A factor for the particle movement/rotation velocity. The default is `1.0`.|
|sprite_scale|float|If you want large particles, you can bump the particle scale to `2.0`, `4.0`, etc. The default value is `1.0`.|
|pixel_ratio|int|If your smoke / fog effect shall show up in a rather pixelated way, you can set the pixel ratio to `2.0`. The default is `1.0` and will make the effect show up in level pixel size.|
|particle_color|color|The particle color; mostly used to control particle transparency. The default is `255, 255, 255, 25` (a light, semi‑transparent white).|
|layer_color|color|The layer color; mostly used to control the overall layer transparency. The default is `255, 255, 255, 255`.|
|center_offset_x_px|int|This will move the center of your smoke effect by the given x offset, given in `px`. The default is `0`.|
|center_offset_y_px|int|This will move the center of your smoke effect by the given y offset, given in `px`. The default is `0`.|
|mode|string|This effect supports two different modes: `smoke` and `fog`. In both modes particles will move around the center. In `smoke` mode particles will appear more transparent the further they are away from the center. That's due to the additive or alpha blending combined with the particle sprite's transparency. In `fog` mode, this effect will be compensated by increasing the sprite opacity the further it is away from the center. This will result in a rather even distribution of particles.|
|blend_mode|string|This allows you to choose between additive, alpha or multiplied blending. Therefore you can choose between the values `add`, `alpha`, or `multiply`. The default value is `add`.|



## Dust

In some cases, rendering a few dust particles can make a room appear a lot more atmospheric and lively. For that reason the Deceptus Engine supports layers of dust particles.
These are rectangles that may contain a given amount of particles that are moved along a flow field.

![](images/mechanism_dust.png)

In order to add a dust layer to your level, insert an object group called `dust`. In there add a rectangle for the range where dust particles should spawn.

![](images/mechanism_dust_tiled.png)

The Dust mechanism supports the custom properties below:

|Custom Property|Type|Description|
|-|-|-|
|z|int|The z index of the layer|
|particle_count|int|The amount of particles to be spawned (mandatory).|
|particle_size_px|int|The particle size, given in game pixels. The default is `2px`.|
|particle_color|color|The particle base color; the default is `rgb(255, 255, 255)`|
|particle_velocity|float|A factor applied to the velocity to make particle movement faster or slower; the default is `100.0`|
|wind_dir_x|float|Wind direction x vector (`-1.0 .. 1.0`); default is `0.0f`|
|wind_dir_y|float|Wind direction y vector (`-1.0 .. 1.0`); default is `0.0f`|
|flowfield_texture|string|A relative path to a flowfield texture, the default is `data/effects/flowfield_3.png`|
|respawn_when_center_reached|bool|Determines whether particles that reach the rectangle’s center are respawned at its borders (default is `true`).|
|allow_texture_updates|bool|When set to `true`, the flow field texture may be updated at runtime (default is `false`).|


## Ambient Occlusion

When you are _done_ with your level design and already went into the polishing phase, it might be the right time to add Ambient Occlusion (AO). Those are pre-baked shadow textures that will be rendered onto your level tiles and will make your level look a lot less sterile.

The workflow how to create Ambient Occlusion tiles is not fully automated but also not too complicated to do by hand. Since you're not doing this every day, it's probably appropriate to run those 3 tools below to generate your AO.

When you look at the different between a level without and with AO, I hope you agree that it's worth the effort.

Level without AO enabled
![](images/level_without_ao.png)

Level with AO enabled
![](images/level_with_ao.png)

### First step: Convert your level layer into an image

Since the AO shadows are based on your level's `level` layer, the first tool draws that one layer into a `png`. It lives in Deceptus Bench, `tools/bench/bench.exe`, which bundles the engine's asset tools: start it without arguments, pick **Rasterize Layer** in the sidebar, pick your `tmx` file, click the `level` layer and press **Save**.

The image always has exactly your map's size (map width times tile width by map height times tile height) with the map origin in its top left corner, which is the coordinate system the engine uses. Tiled's own rasterizer sizes its image from all layers and their pixel offsets instead, so its output does not line up with the level. A pixel offset on the drawn layer itself is not applied.

The same works without a window:

```bash
C:\git\build\data\level-malte>..\..\tools\bench\bench.exe rasterize_layer --show-layer level malte.tmx level.png
```

### Second step: Generate a shadow texture out of the level texture

The bench's **Ambient Occlusion** tool turns all color information in your level layer black, then blurs it and makes it rather transparent so the shadows won't be too intense.

Start the bench without arguments, pick **Ambient Occlusion** in the sidebar and pick the `png` you generated in the first step. Two sliders tune the result while you watch the preview: **Amount** is the shadow's opacity, **Softness** how far it spreads. **Save** writes `level_ao.png` next to your layer.

The same works without a window, which is what the script at the end of this section uses:

```bash
C:\git\build\data\level-malte>..\..\tools\bench\bench.exe generate_ao level.png
[x] processing texture: level.png
[x] written ao texture to: level_ao.png
```

`--alpha` (0..1) and `--softness` (in pixels) set the same two values; `bench.exe generate_ao --help` lists them.

### Third step: Turn the large AO texture into tiles

Your GPU would probably implode if we loaded a texture into it that has the texture size of your level, so we're gonna turn it into tiles.

The bench's **Texture Packer** does this. It loads a very large texture, turns it into a grid and saves every cell that is not entirely empty to a 'packed texture'. Identical cells are stored only once. The output is therefore a new texture plus a 'UV file' which will tell the Deceptus Engine where each cell shall be drawn.

Anyway, you should select a 'good' block size (32x32 is good in most cases) that will allow packing to a texture that is as small as possible. You can play around with the block size and press **Pack** until you generate a texture that is equal or smaller than 4096 x 4096px. It really shouldn't be larger than that. The preview marks every block that was kept in red and every repetition of a block in blue.

Without a window: `bench.exe packtexture --input=level_ao.png --size=32`.


### Last step: Add AO tiles and UV map to your level

Now copy the `<level_name>_ao_tiles.png` and `<level_name>_ao_tiles.uv` to your level directory.

Then create a JSON file `ambient_occlusion.json` with the properties below:

|Property|Type|Description|
|-|-|-|
|`texture_filename`|`string`|Filename of the texture|
|`uv_filename`|`string`|Filename of the UV file|
|`z_index`|`int`|The z index of the layer, the default is the player's z depth.|
|`offset_x_px`|`int`|Layer offset in x in px, default is 0.|
|`offset_y_px`|`int`|Layer offset in y in px, default is 0.|

Here's an example:
```json
{
  "texture_filename": "level_ao_tiles.png",
  "uv_filename": "level_ao_tiles.uv",
  "z_index": 16
}
```

### Gosh, I wanna automate all this!

Okay, okay, okay - here you go.
Place the script below inside your level directory and run it from there.

`generate_ao.bat`
```bash
..\..\tools\bench\bench.exe rasterize_layer --show-layer level my_level.tmx my_level.png
..\..\tools\bench\bench.exe generate_ao my_level.png
..\..\tools\bench\bench.exe packtexture --input=my_level_ao.png --size=64
```
