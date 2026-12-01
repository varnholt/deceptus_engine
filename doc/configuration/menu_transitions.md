# menu_transitions.json

`data/config/menu_transitions.json` describes how one menu screen gives way to the next. It is designer
data, edited by hand. The full description is in [Menu transitions](../menu_transitions.md); this page
only lists what that page leaves out.

Read by: `MenuTransitions::load` and `MenuTransitions::find` in `src/menus/menutransitions.cpp`, loaded
by `Menu::initialize` in `src/menus/menu.cpp`.

## Additions to the menu transitions page

|Key|Type|Default|Unit / range|Note|
|-|-|-|-|-|
|`default`|object|cut, `0` s, `linear`, `left`, `#000000`|-|Optional. Values it leaves out keep these built-in values.|
|`transitions`|array|empty|-|Optional.|
|`transitions[].from`, `.to`|string|`*`|screen name or `*`|A missing value means any screen.|
|`duration_s`|float|from `default`|seconds, >= 0|Not range-checked.|

- Rules with the same specificity are tried in file order; the first match wins.
- A rule with `"from": "*"` and `"to": "*"` never matches; use `default` for that.
- An unknown `effect`, `easing` or `direction` name, or a `color` that is not 7 or 9 characters starting
  with `#`, is logged and that one value is taken from `default`; the rest of the rule still applies.
- A json syntax error, a wrong type, or a `color` of the right length with invalid hex digits right after
  `#` (e.g. `#zz0000`) discards the whole file: every switch becomes a cut until the file is fixed.
  Invalid digits further in (e.g. `#12zz00`) are not detected: the value is cut off there and gives a
  different colour than intended.
- A missing file logs a warning and every switch is a cut.
