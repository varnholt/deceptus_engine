# Menu Transitions

How one menu screen gives way to the next is described in `data/config/menu_transitions.json`. The
menu screens themselves know nothing about it: when a screen is switched, the engine looks up the
pair of screens in this file and plays the transition between the two complete screens.

In development builds the file is read again as soon as it is saved, so a change shows the next time
you switch screens, without restarting the game.

The bench's Menu Transitions page (`tools/bench`) edits the file with a choice of the values below
and a plot of the easing curve, and saves it in the same layout.

## The File

```json
{
   "default": { "effect": "crossfade", "duration_s": 0.2, "easing": "ease_out" },
   "transitions": [
      { "from": "none", "to": "*", "effect": "crossfade", "duration_s": 0.3 },
      { "from": "main", "to": "options", "effect": "slide", "direction": "left", "duration_s": 0.3, "easing": "ease_in_out" },
      { "from": "options", "to": "main", "effect": "slide", "direction": "right", "duration_s": 0.3, "easing": "ease_in_out" },
      { "from": "pause", "to": "main", "effect": "fade_through_color", "color": "#000000", "duration_s": 0.6 }
   ]
}
```

`default` is used for every switch no rule matches. Each entry in `transitions` is a rule for a pair
of screens and only needs the values it changes; everything else comes from `default`.

### Screens

`from` and `to` take one of these names, or `*` for any screen:

|Name|Screen|
|-|-|
|`none`|no menu, e.g. while playing; a rule from `none` describes how a menu appears, a rule to `none` how it closes|
|`main`|title menu|
|`file_select`|save slots|
|`name_select`|entering a name for a new save|
|`options`|options|
|`controls`|controls|
|`video`|video settings|
|`audio`|audio settings|
|`game`|game settings|
|`achievements`|achievements|
|`credits`|credits|
|`pause`|pause menu|

When several rules match a switch, the most specific one wins: a rule naming both screens, then a rule
naming only the screen that goes (`"to": "*"`), then a rule naming only the screen that comes
(`"from": "*"`), then `default`. Closing the menu is a switch to `none` like any other, so without a
rule of its own it plays `default`.

### Values

|Key|Type|Description|
|-|-|-|
|`effect`|string|`cut`, `crossfade`, `fade_through_color`, `slide` or `wipe` (see below)|
|`duration_s`|float|Length of the transition in seconds. `0` behaves like `cut`.|
|`easing`|string|`linear`, `ease_in` (slow start), `ease_out` (slow end) or `ease_in_out` (slow at both ends)|
|`direction`|string|For `slide` and `wipe`: `left`, `right`, `up` or `down`|
|`color`|string|For `fade_through_color`: `#rrggbb` or `#rrggbbaa`|

### Effects

|Effect|What it does|
|-|-|
|`cut`|The new screen replaces the old one at once.|
|`crossfade`|The old screen fades out while the new one fades in.|
|`fade_through_color`|The old screen fades to `color`, then the new screen fades in from it.|
|`slide`|Both screens move in `direction`: the new screen pushes the old one out.|
|`wipe`|An edge travels in `direction` and uncovers the new screen behind it.|

Key presses are ignored while a transition plays, so the player cannot act on a screen that is only
half visible. A closing menu is the exception: the game takes input again at once while the menu's
picture leaves.
