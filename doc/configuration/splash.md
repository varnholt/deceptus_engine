# splash.json

`data/config/splash.json` describes the startup splash animation: canvas, timing, PSD layers and sound
cues. It is designer data, edited by hand. The full description is in
[Splash animation](../splash_screen.md); this page only lists what that page leaves out.

Read by: `SplashAnimation::SplashAnimation` in `src/framework/image/splash_animation.cpp`, started by
`SplashScreen::show` in `src/game/splashscreen.cpp` (called from `Game` in `src/game/game.cpp`).

## Additions to the splash animation page

|Key|Type|Default|Unit / range|Note|
|-|-|-|-|-|
|`canvas`|`[w, h]`|required|canvas units, > 0|Missing or non-positive throws.|
|`duration`|float|required|seconds, > 0|Missing or non-positive throws.|
|`psd`|string|required|path relative to the game folder|Missing, unreadable or invalid PSD throws.|
|`layers`|array|required|-|Must be an array; missing throws.|
|`layers[].psd_layer`|string|required|PSD layer name|Must name a raster layer; a group or missing layer throws.|
|`clear_color`|`[r, g, b]`|`[0, 0, 0]`|integers 0-255|Anything else throws.|
|`opacity`|float|`1`|0-1|Outside the range throws.|
|curve and fade `start`|float|`0`|seconds|Applies to `position`, `scale`, `spread`, `fade_in` and `fade_out` objects.|
|curve and fade `duration`|float|required|seconds, >= 0|Negative throws.|
|curve and fade `easing`|string|`linear`|`linear`, `ease_out_quad`, `smoothstep`|Unknown names throw.|
|curve and fade `power`|float|`1`|> 0|Zero or negative throws.|
|`parts[].rect`|`[x, y, w, h]`|required per part|texture pixels, integers|Must lie inside the layer's texture; otherwise throws.|
|`parts[].offset`|`[x, y]`|`[0, 0]`|canvas units|-|

`position` without a value defaults to the PSD layer's top-left position, in canvas units. Every throw
is caught by `SplashScreen::show`, logged as `startup splash skipped: ...`, and the game starts without
the splash.
