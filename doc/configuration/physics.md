# physics.json

`data/config/physics.json` holds the Box2D world gravity, the size of each Box2D step and the tuning of the player's movement: walking, jumping, dashing, wall sliding, wall jumping, swimming and hard landings.
It is designer data. It is edited by hand or through the physics editor (`F7` in a `DEVELOPMENT_MODE` build, see [Physics editor](#physics-editor)), which can also write the file.
The formulas behind the jump, wall jump, double jump and dash are summarised in [Player jump physics](../game_physics/readme.md); this page is the key reference and explains the units.

Read by: `PhysicsConfiguration::deserialize` in `src/game/physics/physicsconfiguration.cpp` (through `PhysicsConfiguration::getInstance`, which loads the file once on first use).
Written by: `PhysicsConfiguration::serializeToFile`, called from `PhysicsConfigurationUi::draw` in `src/game/physics/physicsconfigurationui.cpp`.
The values are used in the `Level` constructor and `Level::update` (`src/game/level/level.cpp`), `Player` (`src/game/player/player.cpp`), `PlayerJump` (`playerjump.cpp`), `PlayerDash` (`playerdash.cpp`), `PlayerAttackDash` (`playerattackdash.cpp`), `PlayerAnimation` (`playeranimation.cpp`) and `LuaNode::getWorldGravity` (`src/game/level/luanode.cpp`, exposed to scripts as `getGravity`).

## Loading and missing keys

- Every key is optional. Before parsing, all values are reset to the defaults in `src/game/physics/physicsconfiguration.h`; a key that is missing or `null` keeps its default.
- A missing file or invalid json prints the parser error to stderr and leaves every value at its default. There is no other error.
- A key with the wrong json type (for example a string, or a number for the boolean key) throws `nlohmann::json::type_error`, which is not caught: the game stops.
- Integer keys accept fractional numbers and truncate them. Nothing is range-checked.
- The code defaults differ from the shipped values for most keys, so deleting a key changes the feel of the game. The Default column below gives the code default and, where different, the shipped value.

## Units

The code mixes four kinds of unit. Knowing which one a key uses is what makes the numbers readable.

**Metres and pixels.** Box2D works in metres. `PPM` in `src/game/constants.h` is 48 pixels per metre, so one 24 px tile is 0.5 m. All speeds, forces and gravity here are Box2D values in metres, kilograms and seconds of Box2D time. The y axis points down: positive y is downward, so an upward force or speed is negative.

**Steps.** The game simulates in fixed steps of 1/60 s of real time (`FixedTimeStep::steps_per_second` in `src/game/physics/fixedtimestep.h`, used by `Game::update`). Each step runs `Level::update` and `Player::update` once. A fast frame runs no step, a slow frame runs up to five. This rate is fixed in code and is not read from the json.

**`timestep` is the Box2D delta, not the step rate.** `Level::update` passes `timestep` to `b2World::Step` on every step. It ships as 1/35 s, so every 1/60 s of real time the Box2D world advances 1/35 s: Box2D time runs 60/35 = 1.71 times faster than real time. The comment on `FixedTimeStep` says this is deliberate and that the step rate must not be derived from `timestep`. Consequences with the shipped values:

| Box2D value | Per step | Per real second |
|---|---|---|
| speed of 1 m/s | 1/35 m = 1.37 px | 82.3 px |
| walk speed 2.5 m/s | 3.4 px | 206 px |
| gravity 8 m/s² | adds 0.229 m/s of speed | about 1130 px/s² |

Changing `timestep` changes the speed of everything Box2D moves (player, enemies, projectiles, mechanisms with bodies) and the strength of every force-based key below. Several mechanisms (`crusher.cpp`, `deathblock.cpp`, `movingplatform.cpp`) correct their movement with the hard-coded `TIMESTEP_ERROR` in `constants.h`, which was measured for 1/35, so they will drift if `timestep` changes.

**"Per frame" means per step.** The `*_frame_count` and `*_per_frame` keys count simulation steps (60 per real second), not rendered frames. The jump also uses a hard-coded `1/60` in `playerjump.cpp` as its time divisor; see `player_jump_strength`.

**Forces, impulses and direct velocity changes.** Keys are applied in one of three ways, and it decides whether they depend on `timestep` and on the player's mass:

- *Force* (`ApplyForce`, `ApplyForceToCenter`): Box2D changes the speed by force / mass × `timestep` in that step. Jump, wall jump, dash, attack dash, wall slide, swimming up and buoyancy work this way. Most of them multiply by the player's mass first, so their speed change per step is value × `timestep`. Wall slide friction, `player_in_water_force_jump_button` and `in_water_buoyancy_force` are not multiplied by mass.
- *Impulse* (`ApplyLinearImpulse`): changes the speed at once by impulse / mass. The double jump is an impulse of mass × value, so the speed changes by exactly the value, independent of `timestep`.
- *Speed set or scaled directly*: horizontal walking (acceleration, deceleration, speed caps) and the water clamps set the velocity each step. They are independent of mass and `timestep`, but they are applied once per step, so acceleration is in m/s per step.

**Milliseconds and seconds.** Keys ending in `_ms`, `_in_ms` or `_s` are measured on wall clocks (`sf::Clock`, `GlobalClock`, `StopWatch`), not in steps. They keep their real duration whatever the step rate does.

## PhysicsConfiguration

All keys sit in one object named `PhysicsConfiguration`.

### World

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `timestep` | float | 1/60 (ships 0.0285714, 1/35) | seconds of Box2D time per step | Delta passed to `b2World::Step` on every 1/60 s step. Scales the speed of everything in the Box2D world and the effect of every force; see [Units](#units). Positive values only make sense. |
| `gravity` | float | 8.5 (ships 8) | m/s² in Box2D time, positive is down | Gravity of the Box2D world, set when a level is created (`Level::Level`), so a change applies after a level reload. The player feels it times a gravity scale (1 normally, 0.5 in water, 1.35 while falling after a jump, 0 during a dash; the scales are code constants). Lua scripts read it via `getGravity`. Also sets the size of the water buoyancy. |

### Walking and speed caps

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `player_speed_max_walk` | float | 2.5 | m/s | Top horizontal speed on the ground (and when neither in air nor in water). Also the reference speed for `player_jump_speed_factor`. |
| `player_speed_max_air` | float | 4.0 (ships 2.4) | m/s | Top horizontal speed reachable by input while in the air. |
| `player_speed_max_water` | float | 1.5 | m/s | Top horizontal speed reachable by input while in water; takes precedence over the air and walk caps. |
| `player_speed_max_run` | float | 3.5 (ships 3.2) | m/s | Not a speed cap: running is not implemented (the branch in `Player::getMaxVelocity` is commented out). Only used as the upper reference of `player_jump_speed_factor`. Must differ from `player_speed_max_walk`, it is the divisor there. |
| `player_acceleration_ground` | float | 0.1 (ships 0.5) | m/s added per step | Speed a held direction adds each step on the ground, up to the walk cap. 0.5 reaches 2.5 m/s in five steps. |
| `player_acceleration_air` | float | 0.05 (ships 0.5) | m/s added per step | Same while in the air, up to the air cap. |
| `player_deceleration_ground` | float | 0.6 (ships 0.1) | fraction of speed kept per step, 0 to 1 | Horizontal speed is multiplied by this each step while no direction is held, the held direction opposes the motion, or the controller stick is within 0.3 of centre. 0.1 stops almost at once, values near 1 slide. Above 1 would accelerate. |
| `player_deceleration_air` | float | 0.65 (ships 0.05) | fraction kept per step, 0 to 1 | Same while in the air. |
| `player_deceleration_sword_attack` | float | 0.95 | fraction kept per step, 0 to 1 | While a standing sword attack animation plays, horizontal speed is multiplied by this each step and normal input is ignored. Not in the shipped json. |
| `player_max_velocity_horizontal` | float | 10.0 | m/s | Hard clamp on horizontal speed after all other movement, including dashes and conveyor belts. Not in the shipped json. |
| `player_max_velocity_up` | float | 5.0 | m/s, positive number | Hard clamp on upward speed. Skipped for a short time after the player used a bouncer. Not in the shipped json. |
| `player_max_velocity_down` | float | 10.0 | m/s, positive number | Hard clamp on falling speed (terminal velocity). Skipped after a bouncer like the up clamp. Not in the shipped json. |
| `player_friction` | float | 0.0 | Box2D friction coefficient, 0 or more | Friction of the player's fixtures when the body is created. `Player::updateVelocity` overwrites the friction every step (2.0 on slopes, otherwise 0.0), so in practice this only lasts until the first movement update. |

### Jump

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `player_jump_strength` | float | 3.3 (ships 2.68) | see effect | Upward force per jump step: mass × strength × jump speed factor / (1/60) / `player_jump_falloff`. Because the force acts for one Box2D step of `timestep`, the speed gained per step is strength × 60 × `timestep` / falloff: 0.77 m/s per step with the shipped values (gravity removes 0.23 m/s per step). |
| `player_jump_falloff` | float | 6.5 (ships 6) | divisor, above 0 | Divides the jump force. Higher means a weaker jump. Strength and falloff only matter as their ratio. |
| `player_jump_steps` | int | 9 | steps | How many steps the jump force is applied while the jump button stays held. Releasing early ends the jump, which makes the height variable. When the count runs out, gravity scale switches to 1.35 for the fall. The first 5 steps show the jump ignition animation. |
| `player_jump_steps_minimum` | int | 0 | steps, below `player_jump_steps` | Steps the force is applied even if the button is released at once. Not in the shipped json. |
| `player_jump_minimal_duration_in_ms` | int | 80 | ms, wall clock | The jump force is also applied while less than this time has passed since the jump started, regardless of the button. At 60 steps per second, 80 ms is about 5 steps. Overlaps with `player_jump_steps_minimum`; the larger of the two wins. |
| `player_jump_speed_factor` | float | 0.1 | dimensionless | Extra jump force when the horizontal speed is above `player_speed_max_walk`: factor = 1 + value × (speed − walk) / (run − walk). Input cannot exceed the walk speed on the ground, so this rarely applies. |
| `player_jump_after_contact_lost_in_ms` | int | 100 | ms, wall clock | Coyote time: a jump is still accepted this long after the player left the ground without jumping. |
| `player_jump_buffer_in_ms` | int | 100 | ms, wall clock | A jump pressed in the air is remembered this long; if the player lands within it, the jump starts on landing. |

### Double jump

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `player_double_jump_factor` | float | 6.0 | m/s | Needs the DoubleJump skill. The vertical speed is set to 0, then an impulse of mass × factor is applied along +y, which is downward. The first jump-force step after it is multiplied by `player_wall_jump_extra_force` × the resulting downward speed, and that step is what lifts the player. Changing this value therefore changes both the downward kick and the size of the compensating push. |

### Wall slide and wall jump

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `player_wall_slide_friction` | float | 0.7 (ships 0.8) | N per m/s, not mass-scaled | Needs the WallSlide skill. While in the air, touching a wall and holding towards it, a force of −velocity × this is applied each step, braking the slide. |
| `player_wall_jump_vector_x` | float | 6.0 | per unit of mass | Needs the WallJump skill and an active wall slide. Horizontal part of the wall jump direction (away from the wall), multiplied by mass. The player's velocity is set to 0 first. |
| `player_wall_jump_vector_y` | float | 1.0 | per unit of mass | Upward part of the wall jump direction, multiplied by mass (applied as −y). |
| `player_wall_jump_frame_count` | int | 20 | steps | How many steps the wall jump force is applied. Wall sliding is suspended meanwhile. |
| `player_wall_jump_multiplier` | float | 20.0 | dimensionless | Starting multiplier of the wall jump force. Each step: multiplier ×= scale, then += increment, then force = multiplier × direction. |
| `player_wall_jump_multiplier_increment_per_frame` | float | -1.0 | added per step | Added to the multiplier each step. With 20 and −1 over 20 steps the force falls from 19× to 0×. If it crosses zero before the frame count ends, the force reverses towards the wall. |
| `player_wall_jump_multiplier_scale_per_frame` | float | 1.0 | factor per step | Multiplies the stored multiplier each step, so it compounds; 1 leaves it unchanged. |
| `player_wall_jump_lock_key_duration_ms` | int | 500 | ms, wall clock | After a wall jump the direction away from the wall is held pressed and the direction towards it is held released for this long. |
| `player_wall_jump_extra_force` | float | 1.75 | dimensionless | Despite the name, only used by the double jump (the wall jump never sets the flag): scales the first jump-force step after a double jump by this × the vertical speed. |

### Dash

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `player_dash_frame_count` | int | 20 (ships 40) | steps | Steps a dash applies its force. A dash needs the Dash skill and full stamina, cannot restart within 1 s (hard-coded) and sets gravity scale to 0 for its duration. The animation uses the first and last fifth of the count for the start and stop phases. |
| `player_dash_multiplier` | float | 20.0 (ships 40) | dimensionless | Starting multiplier. Each step: multiplier += increment, then ×= scale, then force = multiplier × mass × `player_dash_vector` sideways. |
| `player_dash_multiplier_increment_per_frame` | float | -1.0 | added per step | With 40 and −1 over 40 steps the multiplier goes from 39 to 0. Crossing zero before the end reverses the push. |
| `player_dash_multiplier_scale_per_frame` | float | 1.0 | factor per step | Compounds on the stored multiplier; above 1 grows the dash exponentially. |
| `player_dash_vector` | float | 3.0 (ships 5) | per unit of mass | Force per unit of multiplier, times mass. Also used by the sword attack dash. Speed gained per step is multiplier × vector × `timestep`. |

### Sword attack dash

A short forward push when a sword attack is executed. None of these keys is in the shipped json, so the defaults apply except for the multiplier.

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `player_attack_dash_frame_count` | int | 5 | steps | Steps the push lasts. |
| `player_attack_dash_multiplier` | float | 5.0 (ships 2.5) | dimensionless | Starting multiplier. Each step the decrement is subtracted first, so the first step uses multiplier − decrement. |
| `player_attack_dash_multiplier_decrement_per_frame` | float | 1.0 | subtracted per step | Once the multiplier drops below 0 the push stops early. |
| `player_attack_dash_multiplier_scale_per_frame` | float | 1.0 | factor | Plain factor on the force (scale × multiplier × mass × `player_dash_vector`); not accumulated, despite the name. |

### Hard landing

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `player_hard_landing_damage_enabled` | bool | false | true / false | Whether a hard landing costs health. A contact impulse above 1.0 N·s on the player (unless a bouncer is near) starts a hard landing either way. Must be a json boolean. |
| `player_hard_landing_damage_factor` | float | 20.0 | health per N·s | Damage = (impulse − 1) × factor, truncated to an integer. |
| `player_hard_landing_delay_s` | float | 1.0 | s, wall clock | How long the player is held still after a hard landing. |

### Water

| Key | Type | Default | Unit / range | Effect |
|---|---|---|---|---|
| `player_in_water_time_to_allow_jump_button_ms` | int | 500 | ms, wall clock | After entering water the jump button does nothing for this long. |
| `player_in_water_force_jump_button` | float | -1.0 | N, negative is up, not mass-scaled | Force applied each step while the jump button is held in water (after the delay above). Also resets the jump so leaving the water continues as a normal jump. |
| `in_water_buoyancy_force` | float | 0.03 | factor on the gravity vector, gives N | Each step in water a force of value × (−gravity) is applied, i.e. 0.24 N upward with the shipped gravity. Not multiplied by mass. Works against the water gravity scale of 0.5 (a code constant). |
| `player_in_water_linear_velocity_y_clamp_min` | float | -1.5 | m/s, negative is up | Fastest rising speed in water. |
| `player_in_water_linear_velocity_y_clamp_max` | float | 0.75 | m/s | Fastest sinking speed in water. Must be at least the min value. |

## Example

```json
{
    "PhysicsConfiguration": {
        "timestep": 0.0285714287310839,
        "gravity": 8,
        "player_speed_max_walk": 2.5,
        "player_acceleration_ground": 0.5,
        "player_deceleration_ground": 0.1,
        "player_jump_strength": 2.68,
        "player_jump_falloff": 6,
        "player_jump_steps": 9,
        "player_jump_buffer_in_ms": 100,
        "player_dash_frame_count": 40,
        "player_dash_multiplier": 40.0,
        "player_dash_multiplier_increment_per_frame": -1.0,
        "player_dash_vector": 5.0,
        "player_hard_landing_damage_enabled": false,
        "in_water_buoyancy_force": 0.03
    }
}
```

## Physics editor

In a `DEVELOPMENT_MODE` build, `F7` opens a separate ImGui window (`PhysicsConfigurationUi`) with a slider and a description for each value. Changes take effect at once, except `gravity`, which needs a level reload.

- *File > Save Physics* writes `data/config/physics.json`, relative to the working directory the game was started from, which is not necessarily the repository. It rewrites the whole file: keys sorted alphabetically, 4-space indent, and every key the serializer knows, so keys missing from the shipped file appear after the first save.
- *File > Reload Physics* reads the file again and resets every value that is not in the file to its default, discarding unsaved edits.
- The editor also shows values that are not stored in the json (`player_jump_impulse_factor`, `player_minimum_jump_interval_ms`, the three gravity scales, `player_deceleration_water`). Edits to them last until the next reload or restart.
- In a build with packed assets the game reads the file from the pack, so a saved file is not read back.

## Keys not in sync

Keys the code reads that the shipped json lacks (their defaults apply):

- `player_deceleration_sword_attack`
- `player_max_velocity_horizontal`, `player_max_velocity_up`, `player_max_velocity_down`
- `player_jump_steps_minimum`
- `player_attack_dash_frame_count`, `player_attack_dash_multiplier_decrement_per_frame`, `player_attack_dash_multiplier_scale_per_frame`

Written but never read:

- `player_acceleration_water`: the editor saves it, but `deserialize` does not load it, so the water acceleration is always the default 0.02.

Used by the code but neither read nor written (code constants, editable only in the editor for the session): `player_deceleration_water` (0.95), `player_jump_impulse_factor` (6.0), `player_minimum_jump_interval_ms` (150), and the gravity scales default (1.0), water (0.5) and jump downward (1.35).

Every key in the shipped json is read.
