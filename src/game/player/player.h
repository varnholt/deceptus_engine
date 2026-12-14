#pragma once

#include "game/player/playerinterface.h"

#include "framework/tools/sfmlshader.h"
#include "game/animation/animationpool.h"
#include "game/constants.h"
#include "game/effects/waterbubbles.h"
#include "game/level/chunk.h"
#include "game/level/gamenode.h"
#include "game/player/itemsystem.h"
#include "game/player/playeranimation.h"
#include "game/player/playerattack.h"
#include "game/player/playerattackdash.h"
#include "game/player/playerbelt.h"
#include "game/player/playerbend.h"
#include "game/player/playerclimb.h"
#include "game/player/playercontrols.h"
#include "game/player/playerdash.h"
#include "game/player/playerdive.h"
#include "game/player/playereyepositions.h"
#include "game/player/playerfootsteps.h"
#include "game/player/playerharpoon.h"
#include "game/player/playerjump.h"
#include "game/player/playerledge.h"
#include "game/player/playerpole.h"
#include "game/player/playerjumptrace.h"
#include "game/player/playerplatform.h"
#include "game/player/playerrope.h"
#include "game/player/playerropegrip.h"
#include "game/player/playerspeed.h"
#include "game/player/weaponsystem.h"

#include <SFML/Graphics.hpp>
#include <SFML/System.hpp>
#include "box2d/box2d.h"

#include <chrono>
#include <deque>
#include <functional>
#include <memory>

class Animation;
class GameContactListener;
struct ScreenTransition;
class Weapon;
struct WeaponSystem;
class ItemSystem;

/// \brief main player entity that coordinates rendering, physics, combat, input, and progression state.
class Player : public PlayerInterface
{
   using HighResTimePoint = std::chrono::high_resolution_clock::time_point;
   using ToggleCallback = std::function<void()>;

   /// \brief animation snapshot used to render dash motion blur trails.
   struct PositionedAnimation
   {
      sf::Vector2f _position;
      std::shared_ptr<Animation> _animation;
   };

public:
   /// \brief constructs the player node, initializes subsystems, and registers shared player state.
   /// \param parent optional parent game node.
   Player(GameNode* parent = nullptr);

   /// \brief destroys the player instance.
   ~Player() override;

   /// \brief wires callbacks and input handlers that require fully constructed subsystems.
   void initialize();

   /// \brief creates physics fixtures and places the player at the level start position.
   void initializeLevel();

   /// \brief registers controller button callbacks for jump, dash, and inventory slots.
   void initializeController();

   /// \brief draws player animations, equipped gear, and related visual effects.
   /// \param color color render target.
   /// \param normal normal render target.
   void draw(sf::RenderTarget& color, sf::RenderTarget& normal, const sf::RenderStates& states = {});

   /// \brief draws a translucent stencil version of current player animations.
   /// \param color color render target.
   void drawStencil(sf::RenderTarget& color, const sf::RenderStates& states);

   /// \brief runs one full frame of player simulation, including physics interaction, audio, and animations.
   /// \param dt elapsed frame time.
   void update(const sf::Time& dt);

   /// \brief reloads animation assets and rebinds player animation cycles.
   void reloadAnimationPool();

   /// \brief marks the player as dead, plays death audio, and persists death statistics.
   void die();

   /// \brief resets player runtime state for respawn at the current level start or checkpoint.
   void reset();

   /// \brief evaluates the current death reason from contacts, velocity, health, and external overrides.
   /// \return detected death reason or invalid when alive.
   DeathReason checkDead() const;

   /// \brief reports whether the player currently faces right.
   /// \return true when orientation is right.
   bool isPointingRight() const override;

   /// \brief reports whether the player currently faces left.
   /// \return true when orientation is left.
   bool isPointingLeft() const override;

   /// \brief sets the logical start pixel position used before spawning or resets.
   /// \param x x coordinate in pixels.
   /// \param y y coordinate in pixels.
   void setStartPixelPosition(float x, float y);

   /// \brief gets current player position in pixels with floating-point precision.
   /// \return pixel-space player position.
   const sf::Vector2f& getPixelPositionFloat() const override;

   /// \brief gets current player position in integer pixel coordinates.
   /// \return pixel-space player position rounded to integers.
   const sf::Vector2i& getPixelPositionInt() const override;

   /// \brief sets cached pixel position values.
   /// \param x x coordinate in pixels.
   /// \param y y coordinate in pixels.
   void setPixelPosition(float x, float y);

   /// \brief gets current float hitbox rectangle in pixel space.
   /// \return player rectangle in pixels.
   const sf::FloatRect& getPixelRectFloat() const override;

   /// \brief gets current integer hitbox rectangle in pixel space.
   /// \return integer player rectangle in pixels.
   const sf::IntRect& getPixelRectInt() const override;

   /// \brief gets the player's box2d body.
   /// \return pointer to the dynamic body used for player physics.
   b2Body* getBody() const override;

   /// \brief gets the dedicated foot sensor fixture.
   /// \return pointer to the fixture used for foot area checks.
   b2Fixture* getFootSensorFixture() const override;

   /// \brief computes the current foot sensor aabb in integer pixel coordinates.
   /// \return integer pixel rectangle covering the foot sensor.
   sf::IntRect computeFootSensorPixelIntRect() const;

   /// \brief computes the current foot sensor aabb in floating-point pixel coordinates.
   /// \return float pixel rectangle covering the foot sensor.
   sf::FloatRect computeFootSensorPixelFloatRect() const override;

   /// \brief assigns the box2d world used to create and update player fixtures.
   /// \param world box2d world instance.
   void setWorld(const std::shared_ptr<b2World>& world);

   /// \brief clears the world reference.
   void resetWorld();

   /// \brief synchronizes cached pixel position from the box2d body transform.
   void updatePixelPosition();

   /// \brief stores previous body position and velocity for collision-impact analysis.
   void updatePreviousBodyState();

   /// \brief recomputes cached player pixel-space rectangles from current position.
   void updatePixelRect();

   /// \brief places the player's sprites for the frame about to be drawn.
   /// \note called once per frame after that frame's simulation steps, so it can place the sprites
   ///       between the last two of them. Sprite positions belong in update; draw draws.
   void updateSpritePositions();

   /// \brief where the player's sprites are placed for the frame being drawn.
   /// \return the interpolated position, i.e. not the simulation position from getPixelPositionFloat.
   /// \note anything drawn on the player - the head torch, its helmet - has to use this, or it ends
   ///       up a step away from the body it is supposed to sit on.
   const sf::Vector2f& getSpritePositionPx() const override;

   /// \brief refreshes current world chunk based on player pixel position.
   void updateChunk();

   /// \brief sets player pixel position and teleports the box2d body to match.
   /// \param x x coordinate in pixels.
   /// \param y y coordinate in pixels.
   void setBodyViaPixelPosition(float x, float y) override;

   /// \brief applies a friction value to all player fixtures and resets contact friction caches.
   /// \param f friction coefficient to apply.
   void setFriction(float f);

   /// \brief gets horizontal velocity normalized by the current context-dependent max speed.
   /// \return normalized horizontal velocity where 1.0 equals current max speed.
   float getVelocityNormalized() const;

   /// \brief reports whether player rendering is enabled.
   /// \return true when draw calls should render the player.
   bool getVisible() const override;

   /// \brief enables or disables player rendering.
   /// \param visible true to draw it.
   void setVisible(bool visible) override;

   /// \brief starts alpha fade-out animation for the player sprite.
   /// \param fade_out_speed_factor alpha decay speed multiplier per second.
   void fadeOut(float fade_out_speed_factor = 5.0f) override;

   /// \brief stops fading and restores full player alpha.
   void fadeOutReset() override;

   /// \brief sets the currently contacted ground body used for slope analysis.
   /// \param body ground body currently supporting the player.
   void setGroundBody(b2Body* body) override;

   /// \brief reports whether the player has no foot contacts and is not swimming.
   /// \return true when airborne.
   bool isInAir() const override;
   int32_t getStandingLook() const override;

   /// \brief reports whether the player is currently inside a water atmosphere tile.
   /// \return true when in water.
   bool isInWater() const override;

   /// \brief reports whether the player currently has ground foot contacts.
   /// \return true when at least one foot contact exists.
   bool isOnGround() const override;

   /// \brief reports whether the player is currently in a hard-landing stun.
   /// \return true when the hard-landing stun is active.
   bool isHardLanding() const override;

   /// \brief enters hard-landing state, triggers camera boom, controller rumble, and grunt audio.
   /// \details does nothing while a hard landing is already running.
   void startHardLanding() override;

   /// \brief reports whether the player has entered dead state.
   /// \return true when dead.
   bool isDead() const override;

   /// \brief determines whether upward motion currently passes through one-way wall contacts.
   /// \return true when moving upward while touching one-way walls.
   bool isJumpingThroughOneWayWall();

   /// \brief stores water-state flag for movement and animation systems.
   /// \param inWater true when the player is inside water.
   void setInWater(bool inWater);

   /// \brief gets the player's rendering z index.
   /// \return current z index.
   int getZIndex() const;

   /// \brief sets the player's rendering z index.
   /// \param z z index.
   void setZIndex(int32_t z);

   /// \brief gets the player identifier.
   /// \return numeric player id.
   int getId() const;

   /// \brief stores the latest contact impulse value for hard-landing evaluation.
   /// \param intensity impulse intensity reported by contact resolution.
   void impulse(float intensity) override;

   /// \brief applies damage and optional knockback impulse, with cooldown and invulnerability guards.
   /// \param damage health points to subtract.
   /// \param force knockback vector in pixel units converted to physics impulse.
   void damage(int32_t damage, const sf::Vector2f& force = sf::Vector2f{0.0f, 0.0f}) override;

   /// \brief throws the player with a given velocity; their own movement control is suspended meanwhile, as it
   ///        would otherwise brake a sideways throw away within a few frames.
   /// \param velocity_m_s the player's new velocity in meters per second.
   /// \param duration_s how long the throw keeps control.
   void knockBack(const b2Vec2& velocity_m_s, float duration_s) override;

   /// \brief kills the player by forcing lethal damage and optionally overriding death reason.
   /// \param death_reason optional explicit death reason to persist for animation and logic.
   void kill(std::optional<DeathReason> death_reason = std::nullopt) override;

   /// \brief gets the shared controls object used by the player.
   /// \return shared pointer reference to player controls.
   const std::shared_ptr<PlayerControls>& getControls() const override;

   /// \brief gets jump subsystem state and logic wrapper.
   /// \return reference to player jump subsystem.
   const PlayerJump& getJump() const override;

   /// \brief gets bend and crouch state.
   /// \return reference to player bend subsystem.
   const PlayerBend& getBend() const override;

   /// \brief gets conveyor-belt movement helper.
   /// \return reference to player belt subsystem.
   PlayerBelt& getBelt() override;

   /// \brief gets moving-platform helper state.
   /// \return reference to player platform subsystem.
   PlayerPlatform& getPlatform() override;

   /// \brief gets eye positions reader for current player.
   /// \return reference to eye positions instance.
   const PlayerEyePositions& getEyePositions() const override;

   /// \brief gets player animation controller.
   /// \return shared pointer to player animation instance.
   const std::shared_ptr<PlayerAnimation>& getPlayerAnimation() const override;

   /// \brief gets current chunk index for streaming and logic queries.
   /// \return reference to current chunk coordinates.
   const Chunk& getChunk() const override;

   /// \brief sets a generic toggle callback used by external systems.
   /// \param callback callback invoked by toggle-related logic.
   void setToggleCallback(const ToggleCallback& callback);

private:
   /// \brief creates all player physics fixtures in the assigned box2d world.
   void createPlayerBody();

   /// \brief advances fade-out alpha while fading is active.
   /// \param dt elapsed frame time.
   void updateFadeOut(const sf::Time& dt);

   /// \brief builds animation context and advances animation state machines.
   /// \param dt elapsed frame time.
   void updateAnimation(const sf::Time& dt);

   /// \brief hangs the rope from the hand of the frame on screen, for frames that mark where the hand is.
   void updateRopeHandAnchor();

   /// \brief clamps the rope between the feet of the frame on screen, for frames that mark where the feet are.
   void updateRopeFeetAnchor();

   /// \brief refreshes water entry/exit state, gravity settings, splash effects, and swim velocity cleanup.
   void updateAtmosphere();

   /// \brief refreshes bend/crouch state, crouch collision masks, and kneel audio triggers.
   void updateBendDown();

   /// \brief refreshes dash logic and optionally starts a dash in the requested direction.
   /// \param dir dash direction for this tick, or none for sustain-only updates.
   void updateDash(Dash dir = Dash::None);

   /// \brief refreshes weapon attack input and triggers weapon-specific attack behavior.
   void updateAttack();

   /// \brief refreshes the harpoon state machine that shoots, carries, and releases the rope.
   /// \param dt elapsed frame time.
   void updateHarpoon(const sf::Time& dt);

   /// \brief drives the grab rope subsystem, which grabs, climbs and swings on level ropes.
   /// \param dt elapsed frame time.
   void updateRope(const sf::Time& dt);

   /// \brief advances attack-dash force burst applied after successful sword attacks.
   /// \param dt elapsed frame time.
   void updateAttackDash(const sf::Time& dt);

   /// \brief plays alternating footstep sounds based on grounded movement speed.
   void updateFootsteps();

   /// \brief raycasts the current ground body to refresh slope normal under the player.
   void updateGroundAngle();

   /// \brief advances hard-landing stun state and clears it when safe conditions are met.
   void updateHardLanding();

   /// \brief consumes stored contact impulse to trigger hard-landing effects and optional damage.
   void updateImpulse();

   /// \brief triggers one-way platform drop-through when matching input is active.
   void updateOneWayWallDrop();

   /// \brief applies collision-position corrections for chain-shape hiccup cases.
   void updateChainShapeCollisions();

   /// \brief refreshes facing direction from control orientation output.
   void updateOrientation();

   /// \brief refreshes portal-related logic.
   void updatePortal();

   /// \brief computes desired movement velocity and applies horizontal impulses and speed clamping.
   void updateVelocity();
   void updateKnockBack(const sf::Time& dt);

   /// \brief refreshes all owned weapons with current frame context.
   /// \param dt elapsed frame time.
   void updateWeapons(const sf::Time& dt);

   /// \brief refreshes equipped item system behavior.
   /// \param dt elapsed frame time.
   void updateItems(const sf::Time& dt);

   /// \brief pushes current movement state into the jump subsystem and refreshes jump behavior.
   void updateJump();

   /// \brief grabs a wall ledge the player falls past and climbs onto it when up is pressed.
   void updateLedge();

   /// \brief grabs a pole on up or down, moves the player on it and lets go again.
   void updatePole(const sf::Time& dt);


   /// \brief lets the player pass through the level's floors and walls while he is on a pole.
   /// \param enabled false while he is on a pole, true to collide with the level again.
   void setLevelCollision(bool enabled);

   /// \brief tells whether the player's body centre sits inside a deadly shape.
   /// \details a player standing inside a closed chain loop, as in a water pool, never crosses
   ///          the outline, so no contact starts and the deadly contact count stays at zero.
   /// \return true when a deadly shape holds the player's centre.
   bool isInsideDeadlyShape() const;

   /// \brief lets the dead player drop out of the level instead of standing still.
   void startDeathFall();

   /// \brief moves the falling dead player down by one step.
   void updateDeathFall(const sf::Time& dt);

   /// \brief gives the player his collisions back after a death fall.
   void stopDeathFall();

   bool _death_falling = false;
   float _death_fall_speed_px_s = 0.0f;
   std::vector<uint16_t> _death_fall_mask_bits;
   bool _level_collision_disabled = false;  //!< true while he passes through the level on a pole

   /// \brief refreshes wall-slide dust animation positioning and playback.
   /// \param dt elapsed frame time.
   void updateWallslide(const sf::Time& dt);

   /// \brief refreshes ambient water bubble effects around the player.
   /// \param dt elapsed frame time.
   void updateWaterBubbles(const sf::Time& dt);

   /// \brief refreshes spawn reveal timing, orientation lock, and reveal audio cue.
   void updateSpawn();

   /// \brief advances health and stamina regeneration/drain timers.
   /// \param dt elapsed frame time.
   void updateHealth(const sf::Time& dt);

   /// \brief clears cached dash trail frames and restores animation alpha values.
   void resetMotionBlur();

   /// \brief creates the main player body fixture and stores fixture metadata.
   void createBody();

   /// \brief creates foot, sensor, and wall-slide helper fixtures.
   void createFeet();

   /// \brief switches collision mask bits between standing and crouching profiles.
   /// \param enabled true to enable the feature.
   void setMaskBitsCrouching(bool enabled);

   /// \brief gets movement speed cap for the current movement medium and state.
   /// \return maximum horizontal speed in meters per second.
   float getMaxVelocity() const;

   /// \brief computes desired horizontal velocity from controller analog input.
   /// \param speed speed context containing current velocity and accel/decel parameters.
   /// \return desired horizontal velocity based on controller input.
   float readVelocityFromController(const PlayerSpeed& speed) const;

   /// \brief computes desired horizontal velocity from keyboard movement keys.
   /// \param speed speed context containing current velocity and accel/decel parameters.
   /// \return desired horizontal velocity based on keyboard input.
   float readVelocityFromKeyboard(const PlayerSpeed& speed) const;

   /// \brief chooses input source and computes desired horizontal velocity from provided speed context.
   /// \param speed speed context containing current velocity and accel/decel parameters.
   /// \return desired horizontal velocity for this frame.
   float readDesiredVelocity(const PlayerSpeed& speed) const;

   /// \brief builds speed context from runtime state and computes desired horizontal velocity.
   /// \return desired horizontal velocity for this frame.
   float readDesiredVelocity() const;

   /// \brief gets context-specific deceleration constant.
   /// \return deceleration factor for ground, air, or water.
   float getDeceleration() const;

   /// \brief gets context-specific acceleration constant.
   /// \return acceleration factor for ground, air, or water.
   float getAcceleration() const;

   /// \brief logs jump trajectory samples for jump-tuning diagnostics.
   void traceJumpCurve();

   /// \brief handles high-level key actions such as jump, dash, and inventory use.
   /// \param key lookup key.
   void keyPressed(sf::Keyboard::Key key);

   /// \brief renders accumulated dash trail frames and appends current frame while dashing.
   /// \param color color render target.
   /// \param current_cycle currently selected player animation cycle.
   /// \param draw_position_px current draw position in pixels.
   void drawDash(sf::RenderTarget& color, const std::shared_ptr<Animation>& current_cycle, const sf::Vector2f& draw_position_px);

   /// \brief determines whether hurt-flash logic should skip rendering this frame.
   /// \return true when flashing logic requests draw suppression.
   bool checkDamageDrawSkip() const;

   /// \brief tints the current animation red based on recent damage time.
   /// \param current_cycle animation cycle to recolor.
   void updateHurtColor(const std::shared_ptr<Animation>& current_cycle);

   /// \brief jumps on a jump button press when control state allows player input.
   void jumpPressed();

   /// \brief starts a dash on a dash button press when control state allows player input.
   /// \param dir dash direction.
   void dashPressed(Dash dir);

   /// \brief uses an inventory slot when control state allows inventory interaction.
   /// \param slot inventory slot index.
   void useInventory(int32_t slot);

   // all related to player physics and box2d
   std::shared_ptr<b2World> _world;
   b2Body* _body = nullptr;
   static constexpr int32_t __foot_count = 4u;
   b2Fixture* _body_fixture = nullptr;
   b2Fixture* _foot_fixture[__foot_count]{nullptr, nullptr, nullptr, nullptr};
   b2Fixture* _foot_sensor_fixture = nullptr;
   b2Body* _ground_body = nullptr;
   b2Vec2 _ground_normal;
   b2Vec2 _position_previous_m;
   b2Vec2 _velocity_previous;
   float _impulse{0.0f};

   sf::Vector2f _position_px_f;

   //!< where the player was before the last simulation step. the simulation runs at a fixed rate,
   //!< so a frame drawn between two steps has to be placed between these two positions or it repeats
   //!< a state it has already shown - see RenderInterpolation
   sf::Vector2f _position_px_f_previous;

   //!< where the sprites are placed for the frame about to be drawn, i.e. the interpolated position
   //!< plus the box2d origin offset. Set by updateSpritePositions once per frame
   sf::Vector2f _sprite_position_px;
   sf::Vector2i _position_px_i;
   sf::FloatRect _rect_px_f;
   sf::IntRect _rect_px_i;

   sf::Time _time;
   sf::Clock _clock;
   sf::Clock _damage_clock;
   bool _damage_initialized{false};
   float _knock_back_remaining_s{0.0f};

   bool _points_to_left{false};
   bool _visible{true};
   bool _fade_out{false};
   float _fade_out_alpha{1.0f};
   float _fade_out_speed_factor{10.0f};
   bool _dead{false};
   bool _spawn_complete{false};
   bool _spawn_orientation_locked{false};
   std::optional<DeathReason> _death_reason;

   bool _in_water{false};
   HighResTimePoint _water_entered_time;

   int32_t _z_index{0};
   int32_t _id{0};

   bool _hard_landing{false};
   int32_t _hard_landing_cycles{0};
   HighResTimePoint _timepoint_hard_landing;

   std::shared_ptr<PlayerControls> _controls;
   PlayerAttack _attack;
   PlayerAttackDash _attack_dash;
   PlayerBelt _belt;
   PlayerBend _bend;
   PlayerClimb _climb;
   PlayerDash _dash;
   PlayerEyePositions _eye_positions;
   PlayerFootsteps _footsteps;
   PlayerHarpoon _harpoon;
   PlayerRope _rope;
   PlayerRopeGrip _rope_grip{_rope, _harpoon};
   PlayerJump _jump;
   PlayerJumpTrace _jump_trace;
   PlayerLedge _ledge;
   PlayerPole _pole;
   PlayerPlatform _platform;
   PlayerDive _dive;
   WaterBubbles _water_bubbles;

   std::shared_ptr<PlayerAnimation> _player_animation;
   std::deque<PositionedAnimation> _last_animations;

   sfcompat::Shader _silhouette_shader;  //!< tints the occluded-player silhouette to transparent white

   Chunk _chunk{0, 0};
   AnimationPool _animation_pool{"data/sprites/animations.json"};
};
