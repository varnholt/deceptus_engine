#pragma once

#include <box2d/box2d.h>
#include <SFML/Graphics.hpp>

#include <memory>
#include <optional>

/// \brief lets the player hold on to a pole, climb it up and slide it down.
/// \details Keen 4 has this move. Up grabs a pole in front of him, down grabs one that goes on
///          below his feet. On the pole up climbs and down slides; he passes through floors on
///          the way. He lets go when he jumps, when he slides past the lower end, or when he
///          steps left or right onto a floor.
class PlayerPole
{
public:
   /// \brief what the player does on the pole this frame.
   enum class Motion
   {
      None,   //!< he is not on a pole
      Hold,   //!< he holds on and does not move
      Climb,  //!< he climbs up
      Slide   //!< he slides down
   };

   /// \brief the buttons the pole reacts to.
   struct Input
   {
      bool _up_pressed{false};     //!< grabs a pole in front of him, climbs up on it
      bool _down_pressed{false};   //!< grabs a pole below his feet, slides down on it
      bool _left_pressed{false};   //!< steps off onto a floor
      bool _right_pressed{false};  //!< steps off onto a floor
   };

   /// \brief grabs, moves on and lets go of poles.
   /// \param world the physics world, used to find a floor to step onto.
   /// \param player_rect_px the player's body rect in pixels.
   /// \param on_ground true when the player stands on something.
   /// \param jumping true when the player has just jumped.
   /// \param input the buttons held this frame.
   /// \param dt_s elapsed frame time in seconds.
   void update(
      const std::shared_ptr<b2World>& world,
      const sf::FloatRect& player_rect_px,
      bool on_ground,
      bool jumping,
      const Input& input,
      float dt_s
   );

   /// \brief tells whether the player holds on to a pole.
   bool isAttached() const;

   /// \brief returns what the player does on the pole.
   Motion getMotion() const;

   /// \brief returns the pixel position the player's body centre takes on the pole.
   const sf::Vector2f& getCentrePx() const;

   /// \brief lets go of the pole, e.g. after a death or a level change.
   void reset();

private:
   std::optional<sf::FloatRect> findPole(const sf::Vector2f& point_px) const;
   void attach(const sf::FloatRect& pole_px, const sf::FloatRect& player_rect_px);
   void release();

   std::optional<sf::FloatRect> _pole_px;  //!< the pole he holds on to, empty when he is not on one
   Motion _motion{Motion::None};
   sf::Vector2f _centre_px;
   float _half_height_px{0.0f};
   float _cooldown_s{0.0f};  //!< time left until he may grab a pole again after he let go
};
