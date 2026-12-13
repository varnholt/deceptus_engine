#pragma once

#include <box2d/box2d.h>
#include <SFML/Graphics.hpp>

#include <memory>

/// \brief lets the player grab the corner of a wall he falls past and pull himself up.
/// \details Keen 4 has this move: he hangs on the ledge with his hands and climbs up when
///          the up button is pressed. The grab only happens while he is in the air and the
///          ledge sits within reach of his hands.
class PlayerLedge
{
public:
   /// \brief what the player does while hanging on a ledge this frame.
   enum class Action
   {
      None,    //!< he does not hang on a ledge
      Hang,    //!< he hangs and stays where he is
      Climb,   //!< he pulls himself onto the ledge
      Release  //!< he lets go and falls
   };

   /// \brief looks for a ledge in front of the player and decides what he does with it.
   /// \param world the physics world the rays are cast in.
   /// \param player_rect_px the player's body rect in pixels.
   /// \param player_centre_px the player's body centre in pixels.
   /// \param points_left true when the player faces left.
   /// \param in_air true when the player does not touch the ground.
   /// \param up_pressed true when the up button is held.
   /// \param down_pressed true when the down button is held.
   /// \return what the player does with the ledge this frame.
   Action update(
      const std::shared_ptr<b2World>& world,
      const sf::FloatRect& player_rect_px,
      const sf::Vector2f& player_centre_px,
      bool points_left,
      bool in_air,
      bool up_pressed,
      bool down_pressed
   );

   /// \brief tells whether the player hangs on a ledge right now.
   bool isHanging() const;

   /// \brief drops the hang state, e.g. after a death or a level change.
   void reset();

   /// \brief returns the pixel position the player's body centre takes while he hangs.
   const sf::Vector2f& getHangPositionPx() const;

   /// \brief returns the pixel position the player's body centre takes after he climbs up.
   const sf::Vector2f& getClimbPositionPx() const;

private:
   bool findLedge(
      const std::shared_ptr<b2World>& world,
      const sf::FloatRect& player_rect_px,
      const sf::Vector2f& player_centre_px,
      bool points_left
   );

   bool _hanging{false};
   sf::Vector2f _hang_position_px;
   sf::Vector2f _climb_position_px;
};
