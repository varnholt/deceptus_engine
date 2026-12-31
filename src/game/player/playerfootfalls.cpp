#include "playerfootfalls.h"

#include "game/effects/waterdisturbances.h"

#include <cmath>

namespace
{
constexpr auto footfall_distance_px = 16.0f;
constexpr auto step_strength = 1.4f;
constexpr auto landing_strength = 2.0f;
}  // namespace

void PlayerFootfalls::update(const sf::FloatRect& player_rect_px, bool grounded, WaterDisturbances& disturbances)
{
   if (!grounded)
   {
      _last_footfall_x_px.reset();
      return;
   }

   const sf::Vector2f feet_px{
      player_rect_px.position.x + (player_rect_px.size.x * 0.5f), player_rect_px.position.y + player_rect_px.size.y
   };

   const auto lands = !_last_footfall_x_px.has_value();
   if (lands || (std::abs(feet_px.x - _last_footfall_x_px.value()) > footfall_distance_px))
   {
      disturbances.report({feet_px, lands ? landing_strength : step_strength});
      _last_footfall_x_px = feet_px.x;
   }
}
