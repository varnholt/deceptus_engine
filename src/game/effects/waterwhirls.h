#pragma once

#include <SFML/System/Vector2.hpp>

#include <vector>

/// \brief whirls stirring the water for a while: what floats near a whirl's center circles round it instead of
/// drifting on, what floats towards its edge is swept along less, and once a whirl ends it drifts on as before.
class WaterWhirls
{
public:
   /// \brief starts a whirl.
   /// \param center_px the whirl's center, in pixels.
   /// \param radius_px how far out it reaches, in pixels.
   /// \param turns_per_s turns per second near the center; positive is clockwise on screen, negative counter-clockwise.
   /// \param duration_s how long it lasts, its release included.
   /// \param release_s over this last part its hold eases off, so what it held slows down and drifts on smoothly.
   /// \param release_lift_px_per_s while it lets go, the water in its reach wells up at up to this speed, in pixels
   /// per second, and carries what it held upwards, as when something shoots up through it; 0 for none.
   void
   add(const sf::Vector2f& center_px, float radius_px, float turns_per_s, float duration_s, float release_s, float release_lift_px_per_s);

   /// \brief ages the whirls and removes those that ended.
   /// \param dt_s elapsed time in seconds.
   void update(float dt_s);

   /// \brief moves something floating in the water: round the whirl that holds it, by its own velocity otherwise.
   /// \param position_px where it is, in pixels.
   /// \param velocity_px its own velocity, in pixels per second.
   /// \param dt_s elapsed time in seconds.
   /// \return where it is afterwards, in pixels.
   sf::Vector2f move(const sf::Vector2f& position_px, const sf::Vector2f& velocity_px, float dt_s) const;

private:
   struct Whirl
   {
      sf::Vector2f _center_px;
      float _radius_px = 0.0f;
      float _rad_per_s = 0.0f;
      float _remaining_s = 0.0f;
      float _release_s = 0.0f;
      float _release_lift_px_per_s = 0.0f;
   };

   std::vector<Whirl> _whirls;
};
