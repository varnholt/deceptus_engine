#pragma once

#include <SFML/Graphics/Rect.hpp>

#include <optional>

/// \brief reports where the player's feet come down, so water on the ground can react.
///
/// separate from PlayerFootsteps, whose timing belongs to the walking sound: it is far too sparse for a trail of rings.
class PlayerFootfalls
{
public:
   /// \brief reports a footfall when the player has landed or has walked on far enough.
   /// \param player_rect_px player rectangle in pixels, its bottom centre is where the feet are.
   /// \param grounded true while the player has ground contact.
   void update(const sf::FloatRect& player_rect_px, bool grounded);

private:
   std::optional<float> _last_footfall_x_px;  //!< empty while the player is in the air
};
