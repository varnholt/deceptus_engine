#ifndef GAMEMECHANISMDESERIALIZERCONSTANTS_H
#define GAMEMECHANISMDESERIALIZERCONSTANTS_H

#include <string_view>

/// \brief tmx layer name for blocking rectangle mechanisms.
constexpr std::string_view layer_name_blocking_rects{"blocking_rects"};

/// \brief tmx layer name for bouncer mechanisms.
constexpr std::string_view layer_name_bouncers{"bouncers"};

/// \brief tmx layer name for bubble cube mechanisms.
constexpr std::string_view layer_name_bubble_cube{"bubble_cubes"};

/// \brief tmx layer name for button trigger rectangle mechanisms.
constexpr std::string_view layer_name_button_rects{"button_rects"};

/// \brief tmx layer name for checkpoint mechanisms.
constexpr std::string_view layer_name_checkpoints{"checkpoints"};

/// \brief tmx layer name for collapsing platform mechanisms.
constexpr std::string_view layer_name_collapsing_platforms{"collapsing_platforms"};

/// \brief tmx layer name for controller help mechanisms.
constexpr std::string_view layer_name_controller_help{"controller_help"};

/// \brief tmx layer name for conveyor belt mechanisms.
constexpr std::string_view layer_name_conveyorbelts{"conveyorbelts"};

/// \brief tmx layer name for crusher mechanisms.
constexpr std::string_view layer_name_crushers{"crushers"};

/// \brief tmx layer name for damage rectangle mechanisms.
constexpr std::string_view layer_name_damage_rects{"damage_rects"};

/// \brief tmx layer name for death block mechanisms.
constexpr std::string_view layer_name_death_blocks{"death_blocks"};

/// \brief tmx layer name for destructible blocking rectangle mechanisms.
constexpr std::string_view layer_name_destructible_blocking_rects{"destructible_blocking_rects"};

/// \brief tmx layer name for dialogue mechanisms.
constexpr std::string_view layer_name_dialogues{"dialogues"};

/// \brief tmx layer name for door mechanisms.
constexpr std::string_view layer_name_doors{"doors"};

/// \brief doors that move the player inside the level when he presses up.
constexpr std::string_view layer_name_keen_doors{"keen_doors"};

/// \brief poles the player can climb.
constexpr std::string_view layer_name_climb_poles{"climb_poles"};

/// \brief tmx layer name for dust effects.
constexpr std::string_view layer_name_dust{"dust"};

/// \brief tmx layer name for enemy wall mechanisms.
constexpr std::string_view layer_name_enemy_walls{"enemy_walls"};

/// \brief tmx layer name for extra item mechanisms.
constexpr std::string_view layer_name_extras{"extras"};

/// \brief tmx layer name for fan mechanisms.
constexpr std::string_view layer_name_fans{"fans"};

/// \brief tmx layer name for firefly effects.
constexpr std::string_view layer_name_fireflies{"fireflies"};

/// \brief tmx layer name for footstep surface regions.
constexpr std::string_view layer_name_footstep_surfaces{"footstep_surfaces"};

/// \brief tmx layer name for gateway mechanisms.
constexpr std::string_view layer_name_gateways{"gateways"};

/// \brief tmx layer name for screen-space HUD texts.
constexpr std::string_view layer_name_hud_texts{"hud_texts"};

/// \brief tmx layer name for interaction help overlays.
constexpr std::string_view layer_name_interaction_help{"interaction_help"};

/// \brief tmx layer name for info overlay mechanisms.
constexpr std::string_view layer_name_info_overlays{"info_overlays"};

/// \brief tmx layer name for interval spike mechanisms.
constexpr std::string_view layer_name_interval_spikes{"interval_spikes"};

/// \brief tmx layer name for laser mechanisms.
constexpr std::string_view layer_name_lasers{"lasers"};

/// \brief legacy v1 laser layer name.
constexpr std::string_view layer_name_lasers_v1{"lasers_1"};

/// \brief legacy v2 laser layer name.
constexpr std::string_view layer_name_lasers_v2{"lasers_2"};

/// \brief tmx layer name for lever mechanisms.
constexpr std::string_view layer_name_level_transitions{"level_transitions"};

constexpr std::string_view layer_name_levers{"levers"};

/// \brief tmx layer name for moveable object mechanisms.
constexpr std::string_view layer_name_moveable_objects{"moveable_objects"};

/// \brief tmx layer name for box collider mechanisms.
constexpr std::string_view layer_name_box_colliders{"box_colliders"};

/// \brief tmx layer name for on-off block mechanisms.
constexpr std::string_view layer_name_on_off_blocks{"on_off_blocks"};

/// \brief tmx layer name for moving platform path mechanisms.
constexpr std::string_view layer_name_platform_paths{"platform_paths"};

/// \brief tmx layer name for moving platform mechanisms.
constexpr std::string_view layer_name_platforms{"moving_platforms"};

/// \brief tmx layer name for portal mechanisms.
constexpr std::string_view layer_name_portals{"portals"};

/// \brief tmx layer name for post processing mechanisms.
constexpr std::string_view layer_name_post_processing{"post_processing"};

/// \brief object template type name for post processing mechanisms.
constexpr std::string_view type_name_post_processing{"PostProcessing"};

/// \brief tmx layer name for rope mechanisms.
constexpr std::string_view layer_name_ropes{"ropes"};

/// \brief tmx layer name for rope with light mechanisms.
constexpr std::string_view layer_name_ropes_with_light{"ropes_with_light"};

/// \brief tmx layer name for rotating blade mechanisms.
constexpr std::string_view layer_name_rotating_blades{"rotating_blades"};

/// \brief tmx layer name for sensor rectangle mechanisms.
constexpr std::string_view layer_name_sensor_rects{"sensor_rects"};

/// \brief tmx layer name for shader quad mechanisms.
constexpr std::string_view layer_name_shader_quads{"shader_quads"};

/// \brief tmx layer name for spike ball mechanisms.
constexpr std::string_view layer_name_spike_balls{"spike_balls"};

/// \brief tmx layer name for skill gate mechanisms.
constexpr std::string_view layer_name_skill_gates{"skill_gates"};

/// \brief tmx layer name for smoke effects.
constexpr std::string_view layer_name_smoke_effect{"smoke"};

/// \brief tmx layer name for sound emitter mechanisms.
constexpr std::string_view layer_name_sound_emitters{"sound_emitters"};

/// \brief tmx layer name for spike block mechanisms.
constexpr std::string_view layer_name_spike_blocks{"spike_blocks"};

/// \brief tmx layer name for spikes mechanisms.
constexpr std::string_view layer_name_spikes{"spikes"};

/// \brief tmx layer name for static light mechanisms.
constexpr std::string_view layer_name_static_lights{"static_lights"};

/// \brief tmx layer name for text layer mechanisms.
constexpr std::string_view layer_name_text_layer{"text_layers"};

/// \brief tmx layer name for treasure chest mechanisms.
constexpr std::string_view layer_name_treasure_chests{"treasure_chests"};

/// \brief tmx layer name for toggle spikes mechanisms.
constexpr std::string_view layer_name_toggle_spikes{"toggle_spikes"};

/// \brief tmx layer name for trap spikes mechanisms.
constexpr std::string_view layer_name_trap_spikes{"trap_spikes"};

/// \brief tmx layer name for water damage mechanisms.
constexpr std::string_view layer_name_water_damage{"water_damage"};

/// \brief tmx layer name for water drip mechanisms.
constexpr std::string_view layer_name_water_drips{"water_drips"};

/// \brief tmx layer name for water surface mechanisms.
constexpr std::string_view layer_name_water_surface{"water_surface"};

/// \brief tmx layer name for water surface emitter mechanisms.
constexpr std::string_view layer_name_water_surface_emitter{"water_surface_emitter"};

/// \brief tmx layer name for weather mechanisms.
constexpr std::string_view layer_name_weather{"weather"};

/// \brief tmx layer name for wind mechanisms.
constexpr std::string_view layer_name_wind{"wind"};

/// \brief tmx layer name for zoom rectangle mechanisms.
constexpr std::string_view layer_name_zoom_rects{"zoom_rects"};

/// \brief object template type name for blocking rectangles.
constexpr std::string_view type_name_blocking_rect{"BlockingRect"};

/// \brief object template type name for bouncers.
constexpr std::string_view type_name_bouncer{"Bouncer"};

/// \brief object template type name for bubble cubes.
constexpr std::string_view type_name_bubble_cube{"BubbleCube"};

/// \brief object template type name for button rectangles.
constexpr std::string_view type_name_button_rect{"ButtonRect"};

/// \brief object template type name for checkpoints.
constexpr std::string_view type_name_checkpoint{"CheckPoint"};

/// \brief object template type name for collapsing platforms.
constexpr std::string_view type_name_collapsing_platform{"CollapsingPlatform"};

/// \brief object template type name for controller help objects.
constexpr std::string_view type_name_controller_help{"ControllerHelp"};

/// \brief object template type name for conveyor belts.
constexpr std::string_view type_name_conveyor_belt{"ConveyorBelt"};

/// \brief object template type name for crushers.
constexpr std::string_view type_name_crusher{"Crusher"};

/// \brief object template type name for damage rectangles.
constexpr std::string_view type_name_damage_rect{"DamageRect"};

/// \brief object template type name for death blocks.
constexpr std::string_view type_name_death_block{"DeathBlock"};

/// \brief object template type name for destructible blocking rectangles.
constexpr std::string_view type_name_destructible_blocking_rects{"DestructibleBlockingRect"};

/// \brief object template type name for dialogues.
constexpr std::string_view type_name_dialogue{"Dialogue"};

/// \brief object template type name for doors.
constexpr std::string_view type_name_door{"Door"};

/// \brief object template type name for dust effects.
constexpr std::string_view type_name_dust{"Dust"};

/// \brief object template type name for enemy walls.
constexpr std::string_view type_name_enemy_wall{"EnemyWall"};

/// \brief object template type name for extras.
constexpr std::string_view type_name_extra{"Extra"};

/// \brief object template type name for info overlays.
constexpr std::string_view type_name_info_overlay{"InfoOverlay"};

/// \brief object template type name for fans.
constexpr std::string_view type_name_fan{"Fan"};

/// \brief object template type name for fireflies.
constexpr std::string_view type_name_fireflies{"Fireflies"};

/// \brief object template type name for footstep surfaces.
constexpr std::string_view type_name_footstep_surface{"FootstepSurface"};

/// \brief object template type name for gateways.
constexpr std::string_view type_name_gateway{"Gateway"};

/// \brief object template type name for HUD texts.
constexpr std::string_view type_name_hud_text{"HudText"};

/// \brief object template type name for interaction help.
constexpr std::string_view type_name_interaction_help{"InteractionHelp"};

/// \brief object template type name for lasers.
constexpr std::string_view type_name_laser{"Laser"};

/// \brief object template type name for levers.
constexpr std::string_view type_name_lever{"Lever"};

/// \brief object template type name for moveable objects.
constexpr std::string_view type_name_moveable_object{"MoveableObject"};

/// \brief object template type name for box colliders.
constexpr std::string_view type_name_box_collider{"BoxCollider"};

/// \brief object template type name for on-off blocks.
constexpr std::string_view type_name_on_off_block{"OnOffBlock"};

/// \brief object template type name for moving platforms.
constexpr std::string_view type_name_platform{"MovingPlatform"};

/// \brief object template type name for platform paths.
constexpr std::string_view type_name_platform_path{"PlatformPath"};

/// \brief object template type name for portals.
constexpr std::string_view type_name_portal{"Portal"};

/// \brief object template type name for ropes.
constexpr std::string_view type_name_rope{"Rope"};

/// \brief object template type name for ropes with light.
constexpr std::string_view type_name_rope_with_light{"RopeWithLight"};

/// \brief object template type name for rotating blades.
constexpr std::string_view type_name_rotating_blade{"RotatingBlade"};

/// \brief object template type name for sensor rectangles.
constexpr std::string_view type_name_sensor_rect{"SensorRect"};

/// \brief object template type name for shader quads.
constexpr std::string_view type_name_shader_quad{"ShaderQuad"};

/// \brief object template type name for skill gates.
constexpr std::string_view type_name_skill_gate{"SkillGate"};

/// \brief object template type name for smoke effects.
constexpr std::string_view type_name_smoke_effect{"Smoke"};

/// \brief object template type name for sound emitters.
constexpr std::string_view type_name_sound_emitter{"SoundEmitter"};

/// \brief object template type name for spike balls.
constexpr std::string_view type_name_spike_ball{"SpikeBall"};

/// \brief object template type name for spike blocks.
constexpr std::string_view type_name_spike_block{"SpikeBlock"};

/// \brief object template type name for spikes.
constexpr std::string_view type_name_spikes{"Spikes"};

/// \brief object template type name for static lights.
constexpr std::string_view type_name_static_light{"StaticLight"};

/// \brief object template type name for text layers.
constexpr std::string_view type_name_text_layer{"TextLayer"};

/// \brief object template type name for treasure chests.
constexpr std::string_view type_name_treasure_chest{"TreasureChest"};

/// \brief object template type name for water damage.
constexpr std::string_view type_name_water_damage{"WaterDamage"};

/// \brief object template type name for water surfaces.
constexpr std::string_view type_name_water_surface{"WaterSurface"};

/// \brief object template type name for water surface emitters.
constexpr std::string_view type_name_water_surface_emitter{"WaterSurfaceEmitter"};

/// \brief object template type name for weather effects.
constexpr std::string_view type_name_weather{"Weather"};

/// \brief object template type name for wind mechanisms.
constexpr std::string_view type_name_wind{"Wind"};

/// \brief object template type name for zoom rectangles.
constexpr std::string_view type_name_zoom_rect{"ZoomRect"};

#endif  // GAMEMECHANISMDESERIALIZERCONSTANTS_H
