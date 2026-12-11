#ifndef PLAYERROPE_H
#define PLAYERROPE_H

#include <SFML/Graphics.hpp>

#include "box2d/box2d.h"
#include "game/player/playerropehold.h"

#include <cstdint>
#include <memory>
#include <optional>

class GrabRope;

/// \brief lets the player grab a rope mechanism in the level, climb it and swing on it.
/// \note this is the player side of the GrabRope mechanism. it reads the input, owns up and down while
///       the player hangs, and drives the shared rope hold - the mechanism itself never learns that
///       the player exists. the difference to the harpoon is that the chain here is already built: the
///       harpoon reels by adding and removing segments, this climbs by walking the hold along the
///       chain that the level provides.
class PlayerRope
{
public:
   /// \brief per-frame rope input gathered from player state and controls.
   struct RopeInput
   {
      std::shared_ptr<b2World> _world;
      std::shared_ptr<PlayerControls> _controls;
      b2Body* _player_body{nullptr};
      sf::FloatRect _player_rect_px;
      bool _jump_button_pressed{false};
      bool _move_left_pressed{false};
      bool _move_right_pressed{false};
      bool _in_air{false};
      bool _in_water{false};
      bool _dead{false};

      //!< the harpoon already carries the player, so a grab rope must not take him as well
      bool _carried_elsewhere{false};
   };

   /// \brief grabs, climbs, swings or lets go, depending on the current state and input.
   /// \param dt elapsed frame time.
   /// \param input rope command, environment state and player body.
   void update(const sf::Time& dt, const RopeInput& input);

   /// \brief lets go of the rope and returns to the idle state.
   void reset();

   /// \brief reports whether the player currently hangs on a rope.
   /// \return true while the player hangs.
   bool isAttached() const;

   /// \brief draws the rope the player holds; while he holds it, it is drawn here rather than at its own depth.
   /// \param color color render target.
   /// \param normal normal-map render target.
   /// \param states render states to apply.
   /// \param hand_px where the holding hand is drawn, the rope passes through it; nullopt when no frame marks it.
   /// \param feet_px where the feet clamping the rope are drawn, the rope passes through them; nullopt when no frame marks them.
   void drawHeldRope(
      sf::RenderTarget& color,
      sf::RenderTarget& normal,
      const sf::RenderStates& states,
      const std::optional<sf::Vector2f>& hand_px,
      const std::optional<sf::Vector2f>& feet_px
   );

   /// \brief hangs the rope from this point on the player from now on, the hand that holds it.
   /// \param local_anchor_player point in the player body's local frame in box2d units, nullopt for the default point.
   void setHandAnchor(const std::optional<b2Vec2>& local_anchor_player);

   /// \brief clamps the rope between the player's feet at this point from now on.
   /// \param local_feet_m point in the player body's local frame in box2d units, nullopt when the feet do not clamp it.
   void setFeetAnchor(const std::optional<b2Vec2>& local_feet_m);

   /// \brief returns how much rope there is between the suspension point and the player.
   /// \return length in box2d units.
   float readDistanceAlongRope() const;

   /// \brief returns how much of his push goes into the swing at his height on the rope.
   /// \return share of the full push, from top_swing_push_share at the top of the rope up to 1.
   float readSwingPushShare() const;

   /// \brief reports whether the player still keeps the momentum gained from a released swing.
   /// \return true while the post-release grace period is running.
   bool isReleaseGraceActive() const;

private:
   /// \brief looks for a rope to grab and hangs the player off its closest element.
   /// \param input current rope input.
   void updateGrab(const RopeInput& input);

   /// \brief climbs, swings and checks whether the player wants to let go.
   /// \param dt elapsed frame time.
   /// \param input current rope input.
   void updateHold(const sf::Time& dt, const RopeInput& input);

   /// \brief walks the hold up or down the chain while up or down is held.
   /// \param dt elapsed frame time.
   /// \param input current rope input.
   void updateClimb(const sf::Time& dt, const RopeInput& input);

   /// \brief draws in the gap the player had to the rope when he grabbed it, until his hands are on it.
   /// \param dt elapsed frame time.
   void drawHandsOntoRope(const sf::Time& dt);

   /// \brief carries the player down the rope with the speed he caught it with, braked by its friction.
   /// \param dt elapsed frame time.
   /// \param input current rope input.
   void updateSlide(const sf::Time& dt, const RopeInput& input);

   /// \brief keeps the rope above the hand straight, from its suspension point to the hand, and ties the rest to the hand.
   /// \param player_body player body holding the rope.
   void holdRopeStraight(b2Body* player_body);

   /// \brief moves the hold up (negative) or down (positive) the chain, stopping at its top and end.
   /// \param distance_m distance along the rope in box2d units.
   void moveAlongRope(float distance_m);

   /// \brief reports whether the hold has reached the free end below the last chain element.
   /// \return true at the end of the rope.
   bool isAtRopeEnd() const;

   /// \brief returns the direction from the rope's suspension point to the player.
   /// \param player_body player body.
   /// \return unit vector pointing down the rope.
   b2Vec2 readDirectionDownRope(b2Body* player_body) const;

   /// \brief hangs the player off the chain element closest to him.
   /// \param rope rope to grab.
   /// \param input current rope input.
   void grab(const std::shared_ptr<GrabRope>& rope, const RopeInput& input);

   /// \brief lets go of the rope and starts the momentum grace period.
   void release();

   /// \brief gives a release with the jump button the lift of a jump and a push towards the held side.
   /// \param input current rope input.
   void jumpOff(const RopeInput& input);

   /// \brief moves the hold onto the chain element the current link length points at.
   void bindToElement();

   /// \brief returns the chain element the player hangs on.
   /// \return chain element body, or nullptr when there is no rope.
   b2Body* readHeldElement() const;

   /// \brief returns where along the chain the hand holds the rope.
   /// \return position in elements from the anchor, fractions lie between two elements.
   float readHandElementPosition() const;

   /// \brief returns where along the chain the feet clamp the rope.
   /// \return position in elements from the anchor, nullopt when the feet do not clamp it.
   std::optional<float> readFeetElementPosition() const;

      /// \brief returns the length of the link between the held element and the hand.
   /// \return length in box2d units, with the slack that keeps it from carrying the player.
   float readLooseLinkLength() const;

   PlayerRopeHold _hold;
   std::shared_ptr<GrabRope> _rope;
   std::optional<b2Vec2> _local_feet_m;     //!< where his feet clamp the rope, in the player body's local frame

   int32_t _element_index{0};               //!< index into the rope chain, 0 is the element at the anchor
   float _link_length_m{0.0f};              //!< distance below the held element, always within one segment
   float _segment_length_m{0.0f};           //!< spacing of the chain elements, cached from the rope
   float _grab_gap_m{0.0f};                 //!< what is left of the distance between hands and rope at the grab
   float _slide_speed_mps{0.0f};            //!< how fast the player still slides down the rope after catching it
   float _regrab_blocked_s{0.0f};           //!< keeps letting go from grabbing the same rope again right away
   std::weak_ptr<GrabRope> _released_rope;  //!< the rope just let go of, the only one the block applies to
   float _release_grace_remaining_s{0.0f};
   bool _jump_button_was_pressed{false};
};

#endif  // PLAYERROPE_H
