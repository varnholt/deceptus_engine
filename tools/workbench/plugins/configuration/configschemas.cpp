#include "configschema.h"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <ranges>
#include <utility>

namespace
{
constexpr double byte_maximum = 255.0;
constexpr double percent_maximum = 100.0;

/// \brief the span a slider covers and its step; kept apart from the valid range because most
///        documented ranges are open and a slider still needs two ends
struct Slider
{
   double minimum = 0.0;
   double maximum = 1.0;
   double step = 0.0;
};

/// \brief the valid range a doc states, empty when it states none
struct Range
{
   std::optional<double> minimum;
   std::optional<double> maximum;
   bool is_minimum_exclusive = false;
   bool is_maximum_exclusive = false;
};

/// \brief how many numbers a NumberArray holds and of which kind
struct ArrayShape
{
   std::size_t count = 0;
   bool is_integer = false;
};

Range atLeast(double minimum)
{
   return Range{.minimum = minimum};
}

Range greaterThan(double minimum)
{
   return Range{.minimum = minimum, .is_minimum_exclusive = true};
}

Range between(double minimum, double maximum)
{
   return Range{.minimum = minimum, .maximum = maximum};
}

/// \brief for ratios the docs give as "0 to below 1", where 1 divides by zero or never settles
Range fromUpToBelow(double minimum, double exclusive_maximum)
{
   return Range{.minimum = minimum, .maximum = exclusive_maximum, .is_maximum_exclusive = true};
}

ConfigField plainField(ConfigFieldType type, std::string key, std::string group, OrderedJson default_value, std::string help)
{
   ConfigField field;
   field._key = std::move(key);
   field._type = type;
   field._group = std::move(group);
   field._help = std::move(help);
   field._default = std::move(default_value);
   return field;
}

void applyRange(ConfigField& field, const Range& range, const Slider& slider)
{
   field._minimum = range.minimum;
   field._maximum = range.maximum;
   field._is_minimum_exclusive = range.is_minimum_exclusive;
   field._is_maximum_exclusive = range.is_maximum_exclusive;
   field._slider_minimum = slider.minimum;
   field._slider_maximum = slider.maximum;
   field._step = slider.step;
}

ConfigField numberField(
   ConfigFieldType type,
   std::string key,
   std::string group,
   OrderedJson default_value,
   std::string unit,
   Slider slider,
   std::string help,
   Range range
)
{
   auto field = plainField(type, std::move(key), std::move(group), std::move(default_value), std::move(help));
   field._unit = std::move(unit);
   applyRange(field, range, slider);
   return field;
}

ConfigField floatField(
   std::string key,
   std::string group,
   OrderedJson default_value,
   std::string unit,
   Slider slider,
   std::string help,
   Range range = {}
)
{
   return numberField(
      ConfigFieldType::Float, std::move(key), std::move(group), std::move(default_value), std::move(unit), slider, std::move(help), range
   );
}

ConfigField
intField(std::string key, std::string group, OrderedJson default_value, std::string unit, Slider slider, std::string help, Range range = {})
{
   return numberField(
      ConfigFieldType::Int, std::move(key), std::move(group), std::move(default_value), std::move(unit), slider, std::move(help), range
   );
}

ConfigField boolField(std::string key, std::string group, bool default_value, std::string help)
{
   return plainField(ConfigFieldType::Bool, std::move(key), std::move(group), default_value, std::move(help));
}

ConfigField stringField(std::string key, std::string group, OrderedJson default_value, std::string help)
{
   return plainField(ConfigFieldType::String, std::move(key), std::move(group), std::move(default_value), std::move(help));
}

ConfigField choiceField(std::string key, std::string group, OrderedJson default_value, std::vector<std::string> choices, std::string help)
{
   auto field = plainField(ConfigFieldType::Choice, std::move(key), std::move(group), std::move(default_value), std::move(help));
   field._choices = std::move(choices);
   return field;
}

ConfigField hexColourField(std::string key, std::string group, OrderedJson default_value, std::string help)
{
   return plainField(ConfigFieldType::HexColour, std::move(key), std::move(group), std::move(default_value), std::move(help));
}

ConfigField numberArrayField(
   std::string key,
   std::string group,
   OrderedJson default_value,
   ArrayShape shape,
   std::string unit,
   Slider slider,
   std::string help,
   Range range = {}
)
{
   auto field = numberField(
      ConfigFieldType::NumberArray,
      std::move(key),
      std::move(group),
      std::move(default_value),
      std::move(unit),
      slider,
      std::move(help),
      range
   );
   field._count = shape.count;
   field._is_integer_array = shape.is_integer;
   return field;
}

ConfigField stringArrayField(std::string key, std::string group, OrderedJson default_value, std::string help)
{
   return plainField(ConfigFieldType::StringArray, std::move(key), std::move(group), std::move(default_value), std::move(help));
}

ConfigField jsonField(std::string key, std::string group, OrderedJson default_value, std::string help)
{
   return plainField(ConfigFieldType::Json, std::move(key), std::move(group), std::move(default_value), std::move(help));
}

/// \brief a required key has no default by definition, so the default is dropped here rather than
///        trusted to every call site
ConfigField required(ConfigField field)
{
   field._default = nullptr;
   field._is_required = true;
   return field;
}

ConfigField unused(ConfigField field)
{
   field._is_unused = true;
   return field;
}

// choice lists, written down from the docs

std::vector<std::string> keyboardKeyNames()
{
   constexpr auto digit_count = 10;
   constexpr auto function_key_count = 12;

   std::vector<std::string> names;
   for (auto letter = 'A'; letter <= 'Z'; ++letter)
   {
      names.emplace_back(1, letter);
   }

   for (auto digit = 0; digit < digit_count; ++digit)
   {
      names.push_back(std::format("Num{}", digit));
   }

   for (auto digit = 0; digit < digit_count; ++digit)
   {
      names.push_back(std::format("Numpad{}", digit));
   }

   for (auto function_key = 1; function_key <= function_key_count; ++function_key)
   {
      names.push_back(std::format("F{}", function_key));
   }

   const std::array named_keys{"Escape",   "LControl",  "LShift",   "LAlt",     "LSystem",   "RControl", "RShift", "RAlt",
                               "RSystem",  "Menu",      "LBracket", "RBracket", "Semicolon", "Comma",    "Period", "Apostrophe",
                               "Slash",    "Backslash", "Grave",    "Equal",    "Hyphen",    "Space",    "Enter",  "Backspace",
                               "Tab",      "PageUp",    "PageDown", "End",      "Home",      "Insert",   "Delete", "Add",
                               "Subtract", "Multiply",  "Divide",   "Left",     "Right",     "Up",       "Down",   "Pause"};
   names.insert(names.end(), named_keys.begin(), named_keys.end());
   return names;
}

std::vector<std::string> controllerButtonNames()
{
   return {
      "South",
      "East",
      "West",
      "North",
      "Back",
      "Guide",
      "Start",
      "LeftStick",
      "RightStick",
      "LeftShoulder",
      "RightShoulder",
      "DpadUp",
      "DpadDown",
      "DpadLeft",
      "DpadRight",
   };
}

std::vector<std::string> menuScreenNames()
{
   return {
      "*",
      "none",
      "main",
      "file_select",
      "name_select",
      "options",
      "controls",
      "video",
      "audio",
      "game",
      "achievements",
      "credits",
      "pause",
   };
}

std::vector<std::string> transitionEffectNames()
{
   return {"cut", "crossfade", "fade_through_color", "slide", "wipe"};
}

std::vector<std::string> transitionEasingNames()
{
   return {"linear", "ease_in", "ease_out", "ease_in_out"};
}

std::vector<std::string> transitionDirectionNames()
{
   return {"left", "right", "up", "down"};
}

// game.json and game_release.json

/// \brief game_release.json is a copy of game.json's layout that nothing reads, so both share one list
std::vector<ConfigField> gameConfigurationFields()
{
   const std::string section = "/GameConfiguration/";
   const Slider percent{0.0, percent_maximum, 1.0};

   return {
      intField(
         section + "windowed_width",
         "Window",
         nullptr,
         "px",
         {640.0, 3840.0, 1.0},
         "Window width when not fullscreen. Defaults to the desktop width; smaller values are raised to 640.",
         atLeast(640.0)
      ),
      intField(
         section + "windowed_height",
         "Window",
         nullptr,
         "px",
         {360.0, 2160.0, 1.0},
         "Window height when not fullscreen. Defaults to the desktop height; smaller values are raised to 360.",
         atLeast(360.0)
      ),
      boolField(
         section + "fullscreen",
         "Window",
         false,
         "Start fullscreen at the desktop resolution. On the first run the game replaces this value (windowed in development builds)."
      ),
      boolField(section + "vsync", "Window", true, "Vertical sync."),
      boolField(
         section + "preserve_pixel_precision",
         "Window",
         false,
         "Scale the view onto the window by a whole number only, with bars around it."
      ),
      boolField(
         section + "preserve_aspect_ratio",
         "Window",
         false,
         "Scale both axes by the same factor instead of stretching, with bars on one axis."
      ),
      intField(
         section + "view_width",
         "View",
         640,
         "px",
         {320.0, 1920.0, 1.0},
         "Width of the game's logical view (world pixels on screen); used by the camera, effects and render targets."
      ),
      intField(
         section + "view_height",
         "View",
         360,
         "px",
         {180.0, 1080.0, 1.0},
         "Height of the logical view. Keep the same aspect ratio as the window."
      ),
      floatField(
         section + "brightness", "View", 0.5, "", {0.0, 1.0, 0.01}, "Gamma correction: gamma = 2.2 - (brightness - 0.5).", between(0.0, 1.0)
      ),
      choiceField(
         section + "render_target_profile",
         "View",
         "full",
         {"full", "reduced"},
         "\"reduced\" renders the lighting, normal and atmosphere passes at half size. The Switch defaults to \"reduced\"."
      ),
      intField(
         section + "audio_volume_master",
         "Audio",
         100,
         "%",
         percent,
         "Multiplies the music and sound effect volumes. On the first run the game replaces this value.",
         between(0.0, percent_maximum)
      ),
      intField(section + "audio_volume_sfx", "Audio", 100, "%", percent, "Sound effect volume.", between(0.0, percent_maximum)),
      intField(section + "audio_volume_music", "Audio", 100, "%", percent, "Music volume.", between(0.0, percent_maximum)),
      intField(
         section + "text_speed",
         "Game",
         2,
         "",
         {0.0, 4.0, 1.0},
         "Message box text speed index for the factors 0.5, 0.75, 1.0, 1.5, 2.0. Not checked when read; values outside 0 to 4 index past "
         "the table.",
         between(0.0, 4.0)
      ),
      boolField(section + "rumble", "Game", true, "Controller rumble for player feedback."),
      intField(
         section + "pause_mode",
         "Game",
         0,
         "",
         {0.0, 1.0, 1.0},
         "0 (automatic) pauses the game when the window loses focus, 1 (manual) does not.",
         between(0.0, 1.0)
      ),
      stringField(section + "language", "Game", "en", "Locale id loaded at startup, such as \"en\", \"it\" or \"ja\"."),
      boolField(
         section + "splash_screen", "Game", true, "Show the splash screen at start-up; false skips it, e.g. while working on levels."
      ),
   };
}

ConfigFileSchema gameSchema()
{
   return ConfigFileSchema{
      ._file_name = "game.json",
      ._title = "Game",
      ._summary =
         "The player's settings: window, view, audio, text speed and language; only the seed of the copy in the settings directory.",
      ._doc_page = "doc/configuration/game.md",
      ._fields = gameConfigurationFields(),
   };
}

ConfigFileSchema gameReleaseSchema()
{
   return ConfigFileSchema{
      ._file_name = "game_release.json",
      ._title = "Game (release)",
      ._summary = "Same keys as game.json, but no code, script or build step reads it, so editing it has no effect.",
      ._doc_page = "doc/configuration/game.md",
      ._fields = gameConfigurationFields(),
   };
}

// camera.json

ConfigFileSchema cameraSchema()
{
   const std::string section = "/CameraSystemConfiguration/";

   return ConfigFileSchema{
      ._file_name = "camera.json",
      ._title = "Camera",
      ._summary = "How the camera follows the player: easing, lead, focus zone and panic lines.",
      ._doc_page = "doc/configuration/camera.md",
      ._fields = {
         required(floatField(
            section + "velocity_factor_x",
            "Horizontal",
            nullptr,
            "1/s",
            {0.5, 16.0, 0.1},
            "Horizontal follow rate; higher values ease in faster. Also drives the focus zone shift and the lead.",
            greaterThan(0.0)
         )),
         required(floatField(
            section + "lead_factor_x",
            "Horizontal",
            nullptr,
            "",
            {0.0, 1.0, 0.01},
            "How far ahead of a running player the camera aims. 0 aims at the player, 1 glues the camera to the player.",
            between(0.0, 1.0)
         )),
         required(floatField(
            section + "focus_zone_divider",
            "Horizontal",
            nullptr,
            "",
            {1.0, 200.0, 0.5},
            "Half width of the focus zone is view width / divider. Larger values give a smaller zone.",
            greaterThan(0.0)
         )),
         required(floatField(
            section + "target_shift_factor",
            "Horizontal",
            nullptr,
            "",
            {0.0, 1.0, 0.01},
            "With follow_player_orientation, shifts the focus zone by half width * factor so more of the view lies ahead."
         )),
         required(intField(
            section + "back_in_bounds_tolerance_x",
            "Horizontal",
            nullptr,
            "px",
            {0.0, 100.0, 1.0},
            "Once triggered, the camera follows until the aim point is within this distance of the focus zone centre."
         )),
         required(boolField(
            section + "follow_player_orientation",
            "Horizontal",
            false,
            "Enables the focus zone shift by facing direction (target_shift_factor)."
         )),
         required(floatField(
            section + "velocity_factor_y",
            "Vertical",
            nullptr,
            "1/s",
            {0.5, 12.0, 0.1},
            "Vertical follow rate. Outside panic mode it ramps up over the first second.",
            greaterThan(0.0)
         )),
         required(floatField(
            section + "panic_line_divider",
            "Vertical",
            nullptr,
            "",
            {1.0, 10.0, 0.1},
            "The panic lines lie view height / divider above and below the view centre; crossing one makes the camera catch up.",
            greaterThan(0.0)
         )),
         required(floatField(
            section + "panic_acceleration_factor_y",
            "Vertical",
            nullptr,
            "",
            {0.0, 8.0, 0.1},
            "Replaces the ease-out ramp of the vertical follow speed while in panic mode."
         )),
         required(floatField(
            section + "view_ratio_y",
            "Vertical",
            nullptr,
            "",
            {1.05, 4.0, 0.05},
            "Vertical anchor: with 1.5 the tracked point sits two thirds down the view. Also sets the room lock margins.",
            greaterThan(1.0)
         )),
         required(intField(
            section + "back_in_bounds_tolerance_y",
            "Vertical",
            nullptr,
            "px",
            {0.0, 100.0, 1.0},
            "The vertical follow stops once the player is this close to the view centre."
         )),
         required(intField(
            section + "player_offset_y",
            "Vertical",
            nullptr,
            "px",
            {-48.0, 48.0, 1.0},
            "Added to the player's y position before tracking; positive is down."
         )),
         boolField(section + "camera_shaking_enabled", "Effects", true, "When false, explosions do not shake the screen."),
      },
   };
}

// physics.json

ConfigFileSchema physicsSchema()
{
   const std::string section = "/PhysicsConfiguration/";
   const std::string world = "World";
   const std::string walking = "Walking and speed caps";
   const std::string jump = "Jump";
   const std::string double_jump = "Double jump";
   const std::string wall = "Wall slide and wall jump";
   const std::string dash = "Dash";
   const std::string attack_dash = "Sword attack dash";
   const std::string hard_landing = "Hard landing";
   const std::string water = "Water";

   const Slider speed{0.0, 10.0, 0.05};
   const Slider fraction{0.0, 1.0, 0.01};
   const Slider short_ms{0.0, 500.0, 1.0};
   const Slider increment{-5.0, 5.0, 0.05};
   const Slider compound_scale{0.5, 1.5, 0.01};

   return ConfigFileSchema{
      ._file_name = "physics.json",
      ._title = "Physics",
      ._summary = "Box2D gravity and step size and the player's walking, jumping, dashing, wall and water movement.",
      ._doc_page = "doc/configuration/physics.md",
      ._fields = {
         floatField(
            section + "timestep",
            world,
            1.0 / 60.0,
            "s",
            {0.005, 0.05, 0.0005},
            "Box2D time per 1/60 s step. Scales the speed of everything in the Box2D world and the effect of every force.",
            greaterThan(0.0)
         ),
         floatField(
            section + "gravity",
            world,
            8.5,
            "m/s^2",
            {0.0, 30.0, 0.1},
            "Gravity of the Box2D world, positive is down. Applies after a level reload; Lua reads it via getGravity."
         ),

         floatField(
            section + "player_speed_max_walk",
            walking,
            2.5,
            "m/s",
            speed,
            "Top horizontal speed on the ground. Also the reference speed for player_jump_speed_factor."
         ),
         floatField(section + "player_speed_max_air", walking, 4.0, "m/s", speed, "Top horizontal speed reachable by input in the air."),
         floatField(
            section + "player_speed_max_water",
            walking,
            1.5,
            "m/s",
            {0.0, 6.0, 0.05},
            "Top horizontal speed reachable by input in water; takes precedence over the air and walk caps."
         ),
         floatField(
            section + "player_speed_max_run",
            walking,
            3.5,
            "m/s",
            speed,
            "Not a speed cap (running is not implemented); only the upper reference of player_jump_speed_factor. Must differ from the walk "
            "speed."
         ),
         floatField(
            section + "player_acceleration_ground",
            walking,
            0.1,
            "m/s per step",
            {0.0, 2.0, 0.01},
            "Speed a held direction adds each step on the ground, up to the walk cap."
         ),
         floatField(
            section + "player_acceleration_air",
            walking,
            0.05,
            "m/s per step",
            {0.0, 2.0, 0.01},
            "Speed a held direction adds each step in the air, up to the air cap."
         ),
         floatField(
            section + "player_deceleration_ground",
            walking,
            0.6,
            "",
            fraction,
            "Fraction of the horizontal speed kept per step on the ground while no direction is held. Small values stop at once, values "
            "near 1 slide.",
            between(0.0, 1.0)
         ),
         floatField(
            section + "player_deceleration_air",
            walking,
            0.65,
            "",
            fraction,
            "Fraction of the horizontal speed kept per step in the air while no direction is held.",
            between(0.0, 1.0)
         ),
         floatField(
            section + "player_deceleration_sword_attack",
            walking,
            0.95,
            "",
            fraction,
            "Fraction of the horizontal speed kept per step while a standing sword attack plays; input is ignored meanwhile.",
            between(0.0, 1.0)
         ),
         floatField(
            section + "player_max_velocity_horizontal",
            walking,
            10.0,
            "m/s",
            {0.0, 40.0, 0.5},
            "Hard clamp on horizontal speed after all other movement, including dashes and conveyor belts."
         ),
         floatField(
            section + "player_max_velocity_up",
            walking,
            5.0,
            "m/s",
            {0.0, 20.0, 0.5},
            "Hard clamp on upward speed (a positive number). Skipped shortly after a bouncer."
         ),
         floatField(
            section + "player_max_velocity_down",
            walking,
            10.0,
            "m/s",
            {0.0, 40.0, 0.5},
            "Hard clamp on falling speed (terminal velocity). Skipped shortly after a bouncer."
         ),
         floatField(
            section + "player_friction",
            walking,
            0.0,
            "",
            {0.0, 4.0, 0.05},
            "Friction of the player's fixtures at creation. Overwritten every movement step, so it rarely matters.",
            atLeast(0.0)
         ),

         floatField(
            section + "player_jump_strength",
            jump,
            3.3,
            "",
            {0.0, 10.0, 0.01},
            "Upward force per jump step, divided by player_jump_falloff. Strength and falloff only matter as their ratio."
         ),
         floatField(
            section + "player_jump_falloff",
            jump,
            6.5,
            "",
            {0.5, 20.0, 0.1},
            "Divides the jump force; higher means a weaker jump.",
            greaterThan(0.0)
         ),
         intField(
            section + "player_jump_steps",
            jump,
            9,
            "steps",
            {0.0, 40.0, 1.0},
            "How many steps the jump force is applied while the button stays held; releasing early makes the jump lower."
         ),
         intField(
            section + "player_jump_steps_minimum",
            jump,
            0,
            "steps",
            {0.0, 40.0, 1.0},
            "Steps the jump force is applied even if the button is released at once. Keep below player_jump_steps."
         ),
         intField(
            section + "player_jump_minimal_duration_in_ms",
            jump,
            80,
            "ms",
            short_ms,
            "The jump force is also applied while less than this time has passed since the jump started."
         ),
         floatField(
            section + "player_jump_speed_factor",
            jump,
            0.1,
            "",
            {0.0, 1.0, 0.01},
            "Extra jump force when the horizontal speed is above the walk speed; rarely applies."
         ),
         intField(
            section + "player_jump_after_contact_lost_in_ms",
            jump,
            100,
            "ms",
            short_ms,
            "Coyote time: a jump is still accepted this long after leaving the ground."
         ),
         intField(
            section + "player_jump_buffer_in_ms",
            jump,
            100,
            "ms",
            short_ms,
            "A jump pressed in the air is remembered this long and starts on landing."
         ),

         floatField(
            section + "player_double_jump_factor",
            double_jump,
            6.0,
            "m/s",
            {0.0, 20.0, 0.1},
            "Needs the DoubleJump skill. Size of the downward kick and, through player_wall_jump_extra_force, of the push that lifts the "
            "player."
         ),

         floatField(
            section + "player_wall_slide_friction",
            wall,
            0.7,
            "N per m/s",
            {0.0, 4.0, 0.05},
            "Needs the WallSlide skill. Braking force per m/s while sliding down a wall; not mass-scaled."
         ),
         floatField(
            section + "player_wall_jump_vector_x",
            wall,
            6.0,
            "per kg",
            {0.0, 20.0, 0.1},
            "Needs the WallJump skill. Horizontal part of the wall jump direction, away from the wall."
         ),
         floatField(
            section + "player_wall_jump_vector_y", wall, 1.0, "per kg", {0.0, 10.0, 0.1}, "Upward part of the wall jump direction."
         ),
         intField(
            section + "player_wall_jump_frame_count",
            wall,
            20,
            "steps",
            {0.0, 80.0, 1.0},
            "How many steps the wall jump force is applied; wall sliding is suspended meanwhile."
         ),
         floatField(
            section + "player_wall_jump_multiplier", wall, 20.0, "", {0.0, 80.0, 0.5}, "Starting multiplier of the wall jump force."
         ),
         floatField(
            section + "player_wall_jump_multiplier_increment_per_frame",
            wall,
            -1.0,
            "per step",
            increment,
            "Added to the multiplier each step. Crossing zero before the end reverses the force towards the wall."
         ),
         floatField(
            section + "player_wall_jump_multiplier_scale_per_frame",
            wall,
            1.0,
            "per step",
            compound_scale,
            "Multiplies the multiplier each step, so it compounds; 1 leaves it unchanged."
         ),
         intField(
            section + "player_wall_jump_lock_key_duration_ms",
            wall,
            500,
            "ms",
            {0.0, 2000.0, 10.0},
            "After a wall jump the direction away from the wall stays held for this long."
         ),
         floatField(
            section + "player_wall_jump_extra_force",
            wall,
            1.75,
            "",
            {0.0, 5.0, 0.05},
            "Despite the name, only used by the double jump: scales its first jump-force step."
         ),

         intField(
            section + "player_dash_frame_count",
            dash,
            20,
            "steps",
            {0.0, 120.0, 1.0},
            "Steps a dash applies its force. Gravity is off for the duration."
         ),
         floatField(section + "player_dash_multiplier", dash, 20.0, "", {0.0, 120.0, 0.5}, "Starting multiplier of the dash force."),
         floatField(
            section + "player_dash_multiplier_increment_per_frame",
            dash,
            -1.0,
            "per step",
            increment,
            "Added to the multiplier each step. Crossing zero before the end reverses the push."
         ),
         floatField(
            section + "player_dash_multiplier_scale_per_frame",
            dash,
            1.0,
            "per step",
            compound_scale,
            "Compounds on the multiplier each step; above 1 grows the dash exponentially."
         ),
         floatField(
            section + "player_dash_vector",
            dash,
            3.0,
            "per kg",
            {0.0, 20.0, 0.1},
            "Force per unit of multiplier, times mass. Also used by the sword attack dash."
         ),

         intField(
            section + "player_attack_dash_frame_count", attack_dash, 5, "steps", {0.0, 30.0, 1.0}, "Steps the sword attack push lasts."
         ),
         floatField(
            section + "player_attack_dash_multiplier",
            attack_dash,
            5.0,
            "",
            {0.0, 20.0, 0.1},
            "Starting multiplier; the decrement is subtracted before the first step."
         ),
         floatField(
            section + "player_attack_dash_multiplier_decrement_per_frame",
            attack_dash,
            1.0,
            "per step",
            {0.0, 5.0, 0.05},
            "Subtracted from the multiplier each step; the push stops once it drops below 0."
         ),
         floatField(
            section + "player_attack_dash_multiplier_scale_per_frame",
            attack_dash,
            1.0,
            "",
            {0.0, 4.0, 0.05},
            "Plain factor on the push force; not accumulated, despite the name."
         ),

         boolField(
            section + "player_hard_landing_damage_enabled",
            hard_landing,
            false,
            "Whether a hard landing costs health. A hard landing happens either way."
         ),
         floatField(
            section + "player_hard_landing_damage_factor",
            hard_landing,
            20.0,
            "per N*s",
            {0.0, 100.0, 1.0},
            "Damage = (impulse - 1) * factor, truncated to an integer."
         ),
         floatField(
            section + "player_hard_landing_delay_s",
            hard_landing,
            1.0,
            "s",
            {0.0, 5.0, 0.05},
            "How long the player is held still after a hard landing."
         ),

         intField(
            section + "player_in_water_time_to_allow_jump_button_ms",
            water,
            500,
            "ms",
            {0.0, 2000.0, 10.0},
            "After entering water the jump button does nothing for this long."
         ),
         floatField(
            section + "player_in_water_force_jump_button",
            water,
            -1.0,
            "N",
            increment,
            "Force applied each step while jump is held in water; negative is up, not mass-scaled."
         ),
         floatField(
            section + "in_water_buoyancy_force",
            water,
            0.03,
            "",
            {0.0, 0.5, 0.005},
            "Each step in water a force of value * (-gravity) is applied; not mass-scaled."
         ),
         floatField(
            section + "player_in_water_linear_velocity_y_clamp_min",
            water,
            -1.5,
            "m/s",
            {-5.0, 0.0, 0.05},
            "Fastest rising speed in water; negative is up."
         ),
         floatField(
            section + "player_in_water_linear_velocity_y_clamp_max",
            water,
            0.75,
            "m/s",
            {0.0, 5.0, 0.05},
            "Fastest sinking speed in water. Must be at least the min value."
         ),
      },
   };
}

// tweaks.json

ConfigFileSchema tweaksSchema()
{
   const std::string section = "/Tweaks/";
   const std::string stick = "Stick thresholds";
   const std::string pan = "Camera pan";
   const std::string not_read = "Unused";

   return ConfigFileSchema{
      ._file_name = "tweaks.json",
      ._title = "Tweaks",
      ._summary = "Controller stick thresholds and how the camera pan moves.",
      ._doc_page = "doc/configuration/tweaks.md",
      ._fields = {
         floatField(
            section + "bend_down_threshold",
            stick,
            0.6,
            "axis",
            {0.0, 1.0, 0.01},
            "The left stick's vertical axis must exceed this for the player to bend down.",
            between(0.0, 1.0)
         ),
         floatField(
            section + "cpan_tolerance_x",
            stick,
            0.2,
            "axis",
            {0.0, 0.95, 0.01},
            "Dead zone of the right stick's horizontal axis for camera panning. 1 would divide by zero.",
            fromUpToBelow(0.0, 1.0)
         ),
         floatField(
            section + "cpan_tolerance_y",
            stick,
            0.2,
            "axis",
            {0.0, 0.95, 0.01},
            "Dead zone of the right stick's vertical axis for camera panning.",
            fromUpToBelow(0.0, 1.0)
         ),
         floatField(
            section + "cpan_max_distance_px", pan, 100.0, "px", {0.0, 400.0, 1.0}, "Longest distance the camera pans away from the player."
         ),
         floatField(
            section + "cpan_look_speed_x",
            pan,
            4.0,
            "px/update",
            {0.0, 16.0, 0.1},
            "Horizontal pan speed at full deflection; the keyboard uses the full value."
         ),
         floatField(section + "cpan_look_speed_y", pan, 3.0, "px/update", {0.0, 16.0, 0.1}, "Vertical pan speed at full deflection."),
         floatField(
            section + "cpan_snap_back_factor",
            pan,
            0.85,
            "",
            {0.0, 0.99, 0.01},
            "When panning ends the offset is multiplied by this each update; smaller values snap back faster.",
            fromUpToBelow(0.0, 1.0)
         ),
         boolField(
            section + "cpan_unlimited",
            pan,
            false,
            "Removes the distance and room limits from camera panning (also the cpanlimitoff command)."
         ),
         unused(
            floatField(section + "enter_portal_threshold", not_read, -0.6, "axis", {-1.0, 1.0, 0.01}, "Parsed but not read by any code.")
         ),
         unused(intField(
            section + "player_stencil_alpha",
            not_read,
            40,
            "",
            {0.0, byte_maximum, 1.0},
            "Parsed but not read by any code.",
            between(0.0, byte_maximum)
         )),
      },
   };
}

// controls.json

/// \brief one bindable action with its documented defaults; an empty button means none
struct ControlAction
{
   std::string_view name;
   std::string_view default_key;
   std::string_view default_button;
   std::string_view help;
};

ConfigFileSchema controlsSchema()
{
   constexpr std::array actions{
      ControlAction{"up", "Up", "DpadUp", "Up."},
      ControlAction{"down", "Down", "DpadDown", "Down (also bend down)."},
      ControlAction{"left", "Left", "DpadLeft", "Walk left."},
      ControlAction{"right", "Right", "DpadRight", "Walk right."},
      ControlAction{"jump", "Space", "South", "Jump."},
      ControlAction{"slot_1", "LControl", "West", "Use the item in slot 1."},
      ControlAction{"slot_2", "LAlt", "North", "Use the item in slot 2."},
      ControlAction{"look", "LShift", "", "Hold to pan the camera with the direction keys. No default button: the right stick pans."},
      ControlAction{"action", "Enter", "East", "Action (interact)."},
      ControlAction{"inventory", "Tab", "Back", "Open the inventory."},
   };

   const auto key_names = keyboardKeyNames();
   const auto button_names = controllerButtonNames();

   std::vector<ConfigField> fields;
   for (const auto& action : actions)
   {
      fields.push_back(choiceField(
         std::format("/Controls/keyboard/{}", action.name), "Keyboard", std::string{action.default_key}, key_names, std::string{action.help}
      ));
   }

   for (const auto& action : actions)
   {
      OrderedJson default_button = nullptr;
      if (!action.default_button.empty())
      {
         default_button = std::string{action.default_button};
      }

      fields.push_back(choiceField(
         std::format("/Controls/controller/{}", action.name),
         "Controller",
         std::move(default_button),
         button_names,
         std::string{action.help}
      ));
   }

   return ConfigFileSchema{
      ._file_name = "controls.json",
      ._title = "Controls",
      ._summary = "Keyboard and controller bindings; only the seed of the copy in the settings directory.",
      ._doc_page = "doc/configuration/controls.md",
      ._fields = std::move(fields),
   };
}

// player_light.json and player_headtorch.json

/// \brief the head torch reads the same light keys as the glow but ignores some of them, so the
///        shared list says per use which keys have an effect
struct LightUse
{
   bool is_enabled_read = true;
   bool is_alpha_read = true;
};

std::vector<ConfigField> lightFields(const std::string& prefix, const std::string& group, LightUse use)
{
   const Slider channel{0.0, byte_maximum, 1.0};
   const Range channel_range = between(0.0, byte_maximum);
   const Slider size{0.0, 1024.0, 1.0};
   const Slider offset{-512.0, 512.0, 1.0};

   auto alpha = intField(prefix + "/color_a", group, 80, "", channel, "Light intensity; 0 is invisible.", channel_range);
   if (!use.is_alpha_read)
   {
      alpha = unused(std::move(alpha));
      alpha._help = "No effect: the left light's color_a is used for whichever beam is active.";
   }

   auto enabled = boolField(prefix + "/enabled", group, true, "Whether the light is drawn.");
   if (!use.is_enabled_read)
   {
      enabled = unused(std::move(enabled));
      enabled._help = "No effect: the head torch switches its lights itself.";
   }

   return {
      stringField(
         prefix + "/texture",
         group,
         "data/light/smooth.png",
         "Light texture as a path relative to the game folder (not a file name in data/light)."
      ),
      intField(prefix + "/color_r", group, 255, "", channel, "Red channel of the light colour.", channel_range),
      intField(prefix + "/color_g", group, 255, "", channel, "Green channel of the light colour.", channel_range),
      intField(prefix + "/color_b", group, 255, "", channel, "Blue channel of the light colour.", channel_range),
      std::move(alpha),
      intField(prefix + "/width_px", group, 256, "px", size, "Width the texture is stretched to."),
      intField(prefix + "/height_px", group, 256, "px", size, "Height the texture is stretched to."),
      intField(
         prefix + "/center_offset_x_px",
         group,
         0,
         "px",
         offset,
         "Offset from the centre of the light quad to the point the light and its shadows are cast from."
      ),
      intField(
         prefix + "/center_offset_y_px", group, 0, "px", offset, "Vertical offset from the quad centre to the point the light is cast from."
      ),
      std::move(enabled),
   };
}

ConfigFileSchema playerLightSchema()
{
   return ConfigFileSchema{
      ._file_name = "player_light.json",
      ._title = "Player light",
      ._summary = "The soft glow that always surrounds the player.",
      ._doc_page = "doc/configuration/player_lights.md",
      ._fields = lightFields("", "Light", {}),
   };
}

std::vector<ConfigField> beamFields(const std::string& side, const std::string& group, double default_offset_x_px, LightUse use)
{
   const auto prefix = "/" + side;
   auto fields = lightFields(prefix, group, use);
   fields.push_back(floatField(
      prefix + "/offset_x_px",
      group,
      default_offset_x_px,
      "px",
      {-256.0, 256.0, 0.5},
      "Horizontal offset from the eye to the centre of the beam quad."
   ));
   fields.push_back(floatField(
      prefix + "/offset_y_px", group, -48.0, "px", {-128.0, 128.0, 0.5}, "Vertical offset from the eye to the centre of the beam quad."
   ));
   return fields;
}

ConfigFileSchema playerHeadtorchSchema()
{
   // the code keeps the beam offsets in metres (-3.4, 1.9 and -1.0 at 48 px per metre)
   constexpr double left_offset_x_px = -163.2;
   constexpr double right_offset_x_px = 91.2;

   const std::string dust = "Dust";
   const std::string flicker = "Flicker";
   const std::string jitter = "Jitter";
   const std::string landing_tilt = "Landing tilt";
   const std::string dust_burst = "Dust burst";
   const std::string fade_in = "Fade in";
   const Slider drift{-20.0, 20.0, 0.1};
   const Slider duration{0.05, 3.0, 0.01};

   auto fields = beamFields("left", "Left beam", left_offset_x_px, {.is_enabled_read = false});
   std::ranges::move(
      beamFields("right", "Right beam", right_offset_x_px, {.is_enabled_read = false, .is_alpha_read = false}), std::back_inserter(fields)
   );

   const std::vector<ConfigField> effect_fields{
      boolField("/dust/enabled", dust, false, "Loads the dust shader. Without it neither dust nor flicker is drawn."),
      floatField("/dust/intensity", dust, 1.0, "", {0.0, 4.0, 0.05}, "Brightness of the motes; 0 is no dust.", atLeast(0.0)),
      floatField(
         "/dust/layer_1_size",
         dust,
         6.0,
         "px",
         {0.5, 16.0, 0.1},
         "Noise cell size of the first layer; larger values give larger, fewer motes.",
         greaterThan(0.0)
      ),
      floatField("/dust/layer_1_speed_x", dust, 3.0, "px/s", drift, "Horizontal drift of the first layer."),
      floatField("/dust/layer_1_speed_y", dust, -2.0, "px/s", drift, "Vertical drift of the first layer."),
      floatField(
         "/dust/layer_2_size", dust, 4.0, "px", {0.5, 16.0, 0.1}, "Noise cell size of the second, fainter layer.", greaterThan(0.0)
      ),
      floatField("/dust/layer_2_speed_x", dust, -2.0, "px/s", drift, "Horizontal drift of the second layer."),
      floatField("/dust/layer_2_speed_y", dust, 3.5, "px/s", drift, "Vertical drift of the second layer."),
      floatField("/flicker/speed", flicker, 3.0, "1/s", {0.0, 20.0, 0.1}, "How fast the brightness changes. Needs dust enabled."),
      floatField(
         "/flicker/amount",
         flicker,
         0.12,
         "",
         {0.0, 1.0, 0.01},
         "Largest fraction of the brightness taken away; 0 disables the flicker.",
         between(0.0, 1.0)
      ),
      floatField("/jitter/duration_s", jitter, 0.4, "s", duration, "Length of the shake after a hard landing.", greaterThan(0.0)),
      floatField(
         "/jitter/magnitude_m", jitter, 0.12, "m", {0.0, 1.0, 0.01}, "Largest displacement, at the start of the shake (1 m = 48 px)."
      ),
      floatField(
         "/landing_tilt/duration_s", landing_tilt, 0.8, "s", duration, "Time to ease back to level after a landing.", greaterThan(0.0)
      ),
      floatField("/landing_tilt/max_degrees", landing_tilt, 6.0, "deg", {0.0, 30.0, 0.5}, "Tilt at the moment of landing."),
      floatField(
         "/dust_burst/duration_s", dust_burst, 0.5, "s", duration, "Length of the dust burst after a hard landing.", greaterThan(0.0)
      ),
      floatField(
         "/dust_burst/peak_multiplier",
         dust_burst,
         4.0,
         "",
         {1.0, 10.0, 0.1},
         "Dust intensity factor at the start of the burst.",
         atLeast(1.0)
      ),
      floatField(
         "/fade_in/duration_s",
         fade_in,
         0.5,
         "s",
         duration,
         "Length of the beam and helmet fade-in when the player appears. The section is optional.",
         greaterThan(0.0)
      ),
   };
   fields.insert(fields.end(), effect_fields.begin(), effect_fields.end());

   return ConfigFileSchema{
      ._file_name = "player_headtorch.json",
      ._title = "Player head torch",
      ._summary = "The head torch beam for each facing direction and the dust, flicker, jitter and tilt effects that animate it.",
      ._doc_page = "doc/configuration/player_lights.md",
      ._fields = std::move(fields),
   };
}

// footsteps.json

ConfigFileSchema footstepsSchema()
{
   const std::string group = "Surface";

   return ConfigFileSchema{
      ._file_name = "footsteps.json",
      ._title = "Footsteps",
      ._summary = "The walkable surfaces and the footstep samples played on each of them.",
      ._doc_page = "doc/configuration/footsteps.md",
      ._fields =
         {
            required(stringField(
               "/default_surface", "Root", nullptr, "Surface used where neither a footstep surface rectangle nor the level names one."
            )),
         },
      ._record_lists = {
         ConfigRecordList{
            ._key = "/surfaces",
            ._title = "Surfaces",
            ._record_title_key = "/surface",
            ._help = "One entry per surface. A faulty entry stops loading there; the entries after it are missing.",
            ._fields = {
               required(
                  stringField("/surface", group, nullptr, "Name the level data refers to. If two entries share it, the later one wins.")
               ),
               required(floatField(
                  "/volume",
                  group,
                  nullptr,
                  "",
                  {0.0, 1.0, 0.01},
                  "Sample volume, multiplied with the master and sound effects volumes; 0 to 1 makes sense."
               )),
               required(stringArrayField(
                  "/left", group, nullptr, "Samples for the left foot, file names in data/sounds. An empty list makes that foot silent."
               )),
               required(stringArrayField("/right", group, nullptr, "Samples for the right foot, file names in data/sounds.")),
            },
         },
      },
   };
}

// menus.json

ConfigFileSchema menusSchema()
{
   const std::string top_level = "Top level";
   const std::string inventory = "Inventory";
   const Slider duration{0.05, 3.0, 0.05};
   constexpr ArrayShape slot_pair{.count = 2, .is_integer = false};

   return ConfigFileSchema{
      ._file_name = "menus.json",
      ._title = "Menus",
      ._summary = "Slide times of the in-game menu pages and the button icon positions on the inventory page.",
      ._doc_page = "doc/configuration/menus.md",
      ._fields = {
         required(floatField(
            "/duration_show",
            top_level,
            nullptr,
            "s",
            duration,
            "Length of the slide-in animation of the inventory, map and archives pages.",
            greaterThan(0.0)
         )),
         required(floatField(
            "/duration_hide", top_level, nullptr, "s", duration, "Length of the slide-out animation of the same pages.", greaterThan(0.0)
         )),
         numberArrayField(
            "/inventory/slot_badge_x_px",
            inventory,
            OrderedJson::array({65, 113}),
            slot_pair,
            "px",
            {0.0, 640.0, 1.0},
            "x of the small button icons on the slot plates of the profile panel; slot 1, then slot 2."
         ),
         floatField("/inventory/slot_badge_y_px", inventory, 138.0, "px", {0.0, 360.0, 1.0}, "y of both slot badges."),
         numberArrayField(
            "/inventory/equip_hint_x_px",
            inventory,
            OrderedJson::array({543, 570}),
            slot_pair,
            "px",
            {0.0, 640.0, 1.0},
            "x of the large button icons next to the equip label; slot 1, then slot 2."
         ),
         floatField("/inventory/equip_hint_y_px", inventory, 246.0, "px", {0.0, 360.0, 1.0}, "y of both equip hints."),
      },
   };
}

// menu_transitions.json

ConfigFileSchema menuTransitionsSchema()
{
   const std::string group = "Default";
   const std::string rule = "Rule";
   const Slider duration{0.0, 2.0, 0.05};

   return ConfigFileSchema{
      ._file_name = "menu_transitions.json",
      ._title = "Menu transitions",
      ._summary = "How one menu screen gives way to the next.",
      ._doc_page = "doc/configuration/menu_transitions.md",
      ._fields =
         {
            choiceField("/default/effect", group, "cut", transitionEffectNames(), "Effect of every switch no rule matches."),
            floatField(
               "/default/duration_s",
               group,
               0.0,
               "s",
               duration,
               "Length of the transition; 0 behaves like cut. Not range-checked.",
               atLeast(0.0)
            ),
            choiceField("/default/easing", group, "linear", transitionEasingNames(), "Easing of the transition."),
            choiceField(
               "/default/direction", group, "left", transitionDirectionNames(), "For slide and wipe: the direction of the movement."
            ),
            hexColourField("/default/color", group, "#000000", "For fade_through_color: the colour passed through, #rrggbb or #rrggbbaa."),
         },
      ._record_lists = {
         ConfigRecordList{
            ._key = "/transitions",
            ._title = "Transitions",
            ._record_title_key = "/from",
            ._help = "Rules for pairs of screens. The most specific match wins; equally specific rules are tried in file order. "
                     "Values a rule leaves out come from default.",
            ._fields = {
               choiceField("/from", rule, "*", menuScreenNames(), "Screen that goes, or * for any screen."),
               choiceField("/to", rule, "*", menuScreenNames(), "Screen that comes, or * for any screen."),
               choiceField("/effect", rule, nullptr, transitionEffectNames(), "Effect; taken from default when missing."),
               floatField(
                  "/duration_s", rule, nullptr, "s", duration, "Length of the transition; taken from default when missing.", atLeast(0.0)
               ),
               choiceField("/easing", rule, nullptr, transitionEasingNames(), "Easing; taken from default when missing."),
               choiceField("/direction", rule, nullptr, transitionDirectionNames(), "For slide and wipe; taken from default when missing."),
               hexColourField("/color", rule, nullptr, "For fade_through_color, #rrggbb or #rrggbbaa; taken from default when missing."),
            },
         },
      },
   };
}

// splash.json

ConfigFileSchema splashSchema()
{
   const std::string animation = "Animation";
   const std::string layer = "Layer";
   const std::string motion = "Motion";
   const std::string fades = "Opacity";
   constexpr ArrayShape pair{.count = 2, .is_integer = false};
   constexpr ArrayShape rgb{.count = 3, .is_integer = true};

   return ConfigFileSchema{
      ._file_name = "splash.json",
      ._title = "Splash",
      ._summary = "The startup splash animation: canvas, timing, psd layers and sound cues.",
      ._doc_page = "doc/configuration/splash.md",
      ._fields =
         {
            required(numberArrayField(
               "/canvas",
               animation,
               nullptr,
               pair,
               "",
               {1.0, 3840.0, 1.0},
               "Reference size [width, height] the canvas is fitted into the window with; both must be positive.",
               greaterThan(0.0)
            )),
            required(
               floatField("/duration", animation, nullptr, "s", {0.5, 30.0, 0.1}, "Length of the whole animation.", greaterThan(0.0))
            ),
            required(stringField("/psd", animation, nullptr, "Path of the psd file, relative to the game folder.")),
            numberArrayField(
               "/clear_color",
               animation,
               OrderedJson::array({0, 0, 0}),
               rgb,
               "",
               {0.0, byte_maximum, 1.0},
               "Background colour as [r, g, b], integers 0 to 255.",
               between(0.0, byte_maximum)
            ),
            jsonField(
               "/sounds",
               "Sounds",
               OrderedJson::array(),
               "Sound cues, each with a sample file name in data/sounds and a start time in seconds within the animation."
            ),
         },
      ._record_lists = {
         ConfigRecordList{
            ._key = "/layers",
            ._title = "Layers",
            ._record_title_key = "/psd_layer",
            ._help = "Sprite layers, drawn in array order.",
            ._fields = {
               required(stringField("/psd_layer", layer, nullptr, "Name of a raster layer in the psd; a group or missing layer throws.")),
               jsonField(
                  "/position",
                  motion,
                  nullptr,
                  "A constant [x, y] or a curve object with from, to, start, duration, easing and power. Defaults to the psd layer's "
                  "top-left."
               ),
               jsonField("/scale", motion, OrderedJson::array({1, 1}), "A constant [x, y] or a curve object, like position."),
               jsonField(
                  "/spread",
                  motion,
                  OrderedJson::array({1, 1}),
                  "Scales the parts' offsets without stretching them; a constant [x, y] or a curve object."
               ),
               numberArrayField(
                  "/origin", motion, OrderedJson::array({0, 0}), pair, "", {0.0, 1.0, 0.01}, "Normalized anchor within each sprite region."
               ),
               floatField(
                  "/opacity",
                  fades,
                  1.0,
                  "",
                  {0.0, 1.0, 0.01},
                  "Multiplied with the psd layer's opacity; outside 0 to 1 throws.",
                  between(0.0, 1.0)
               ),
               jsonField(
                  "/fade_in", fades, nullptr, "Optional fade object with start, duration, easing and power; multiplies the opacity."
               ),
               jsonField("/fade_out", fades, nullptr, "Optional fade object like fade_in; the power applies after reversing the easing."),
               jsonField(
                  "/parts",
                  "Parts",
                  nullptr,
                  "Optional texture rectangles [x, y, w, h] with an offset each; without it the whole texture is drawn."
               ),
            },
         },
      },
   };
}

// achievements.json and treasures.json

/// \brief both files share one format: an id mapped to a translatable name and description
ConfigRecordList textDefinitionList(std::string title, std::string help)
{
   const std::string group = "Entry";

   return ConfigRecordList{
      ._key = "",
      ._title = std::move(title),
      ._record_title_key = "/id",
      ._help = std::move(help),
      ._fields = {
         required(
            stringField("/id", group, nullptr, "Identifier scripts and level objects use. If two entries share it, the later one wins.")
         ),
         required(stringField("/name", group, nullptr, "Display name in English, passed through tr() for translation.")),
         required(stringField("/description", group, nullptr, "Description in English, passed through tr().")),
      },
   };
}

ConfigFileSchema achievementsSchema()
{
   return ConfigFileSchema{
      ._file_name = "achievements.json",
      ._title = "Achievements",
      ._summary = "Display name and description per achievement id; loaded, but no menu shows them yet.",
      ._doc_page = "doc/configuration/achievements_and_treasures.md",
      ._record_lists = {
         textDefinitionList("Achievements", "Ids are earned from Lua with addAchievement and do not have to appear here."),
      },
   };
}

ConfigFileSchema treasuresSchema()
{
   return ConfigFileSchema{
      ._file_name = "treasures.json",
      ._title = "Treasures",
      ._summary = "Display name and description per treasure id, shown in the Archives menu.",
      ._doc_page = "doc/configuration/achievements_and_treasures.md",
      ._record_lists = {
         textDefinitionList(
            "Treasures",
            "The id must also be the extra's object name in the level and an animation in extra_animations.json, "
            "or the Archives menu crashes."
         ),
      },
   };
}

// savestate.json

ConfigFileSchema savestateSchema()
{
   const std::string slot = "Slot";
   const std::string player = "Player";

   const auto default_extras = OrderedJson{
      {"health", {{"lives", 1}, {"health", 4}, {"health_max", 12}}},
      {"skills", {{"skills", 0}}},
   };
   const auto default_stats = OrderedJson{{"death_count_overall", 0}, {"death_count_current_level", 0}};

   return ConfigFileSchema{
      ._file_name = "savestate.json",
      ._title = "Save state",
      ._summary = "Seed for the player's save slots; the game reads and writes its own copy in the settings directory.",
      ._doc_page = "doc/configuration/savestate.md",
      ._record_lists = {
         ConfigRecordList{
            ._key = "",
            ._title = "Save slots",
            ._record_title_key = "/playerinfo/name",
            ._help = "One entry per save slot; the game has three. A slot with an empty name counts as empty.",
            ._fields = {
               intField(
                  "/levelindex", slot, 0, "", {0.0, 20.0, 1.0}, "Index into levels.json of the level the slot resumes in.", atLeast(0.0)
               ),
               jsonField(
                  "/checkpoints",
                  slot,
                  OrderedJson::object(),
                  "Checkpoint index reached per level description file name; a level without an entry starts at its start position."
               ),
               jsonField("/levelstate", slot, nullptr, "Saved mechanism state per level description file name, written by the level."),
               jsonField("/progress", slot, OrderedJson::array(), "Script progress flags, set and queried from level Lua scripts."),
               required(stringField(
                  "/playerinfo/name", player, nullptr, "Slot name shown in the file select menu. Required whenever playerinfo is present."
               )),
               jsonField(
                  "/playerinfo/inventory",
                  player,
                  OrderedJson::object(),
                  "items: array of item names; slots: the two item names on the item buttons."
               ),
               jsonField(
                  "/playerinfo/extras",
                  player,
                  default_extras,
                  "health (lives, health, health_max) and skills (a bit mask); both required once extras is present."
               ),
               jsonField("/playerinfo/stats", player, default_stats, "death_count_overall and death_count_current_level."),
               jsonField(
                  "/playerinfo/weapons",
                  player,
                  OrderedJson::object(),
                  "weapons: names out of bow, gun, sword, harpoon; selected: the selected weapon."
               ),
               jsonField("/playerinfo/achievements", player, OrderedJson::object(), "earned: achievement ids."),
               jsonField("/playerinfo/treasures", player, OrderedJson::object(), "collected: treasure ids, in pickup order."),
            },
         },
      },
   };
}

std::vector<ConfigFileSchema> buildConfigFileSchemas()
{
   std::vector<ConfigFileSchema> schemas;
   schemas.push_back(gameSchema());
   schemas.push_back(gameReleaseSchema());
   schemas.push_back(cameraSchema());
   schemas.push_back(physicsSchema());
   schemas.push_back(tweaksSchema());
   schemas.push_back(controlsSchema());
   schemas.push_back(playerLightSchema());
   schemas.push_back(playerHeadtorchSchema());
   schemas.push_back(footstepsSchema());
   schemas.push_back(menusSchema());
   schemas.push_back(menuTransitionsSchema());
   schemas.push_back(splashSchema());
   schemas.push_back(achievementsSchema());
   schemas.push_back(treasuresSchema());
   schemas.push_back(savestateSchema());
   return schemas;
}

}  // namespace

std::span<const ConfigFileSchema> configFileSchemas()
{
   static const auto schemas = buildConfigFileSchemas();
   return schemas;
}

const ConfigFileSchema* findConfigFileSchema(std::string_view file_name)
{
   const auto schemas = configFileSchemas();
   const auto it = std::ranges::find(schemas, file_name, &ConfigFileSchema::_file_name);
   if (it == schemas.end())
   {
      return nullptr;
   }

   return &(*it);
}

const ConfigField* findConfigField(const ConfigFileSchema& schema, std::string_view key)
{
   const auto it = std::ranges::find(schema._fields, key, &ConfigField::_key);
   if (it == schema._fields.end())
   {
      return nullptr;
   }

   return &(*it);
}
