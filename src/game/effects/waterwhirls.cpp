#include "waterwhirls.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
//! a whirl holds what floats within this share of its radius completely; further out its hold fades to nothing at its edge
constexpr auto core_share = 0.75f;
}  // namespace

void WaterWhirls::add(
   const sf::Vector2f& center_px,
   float radius_px,
   float turns_per_s,
   float duration_s,
   float release_s,
   float release_lift_px_per_s
)
{
   _whirls.push_back(
      Whirl{center_px, radius_px, turns_per_s * 2.0f * std::numbers::pi_v<float>, duration_s, release_s, release_lift_px_per_s}
   );
}

void WaterWhirls::update(float dt_s)
{
   for (auto& whirl : _whirls)
   {
      whirl._remaining_s -= dt_s;
   }

   std::erase_if(_whirls, [](const auto& whirl) { return whirl._remaining_s <= 0.0f; });
}

sf::Vector2f WaterWhirls::move(const sf::Vector2f& position_px, const sf::Vector2f& velocity_px, float dt_s) const
{
   // the strongest whirl around the position holds it: 1 in its core, falling to 0 at its edge
   const Whirl* holding_whirl = nullptr;
   auto hold = 0.0f;
   auto lift_px_per_s = 0.0f;
   for (const auto& whirl : _whirls)
   {
      const auto offset_px = position_px - whirl._center_px;
      const auto distance_px = std::hypot(offset_px.x, offset_px.y);
      const auto core_px = whirl._radius_px * core_share;
      const auto reach_hold = std::clamp((whirl._radius_px - distance_px) / (whirl._radius_px - core_px), 0.0f, 1.0f);

      // smoothstep while it releases: what it held neither jerks out of its circle nor jumps to full speed
      const auto release = (whirl._release_s > 0.0f) ? std::clamp(whirl._remaining_s / whirl._release_s, 0.0f, 1.0f) : 1.0f;
      const auto whirl_hold = reach_hold * release * release * (3.0f - (2.0f * release));

      // the lift swells and dies away while it lets go, so nothing is jerked up or dropped
      if (release < 1.0f)
      {
         const auto whirl_lift = reach_hold * whirl._release_lift_px_per_s * std::sin(std::numbers::pi_v<float> * (1.0f - release));
         lift_px_per_s = std::max(lift_px_per_s, whirl_lift);
      }
      if (whirl_hold > hold)
      {
         hold = whirl_hold;
         holding_whirl = &whirl;
      }
   }

   auto moved_px = position_px;
   if (holding_whirl != nullptr)
   {
      // turned round the center rather than pushed along a tangent, so what is held stays on its circle
      const auto angle_rad = holding_whirl->_rad_per_s * hold * dt_s;
      const auto offset_px = position_px - holding_whirl->_center_px;
      moved_px = holding_whirl->_center_px + sf::Vector2f{
                                                (offset_px.x * std::cos(angle_rad)) - (offset_px.y * std::sin(angle_rad)),
                                                (offset_px.x * std::sin(angle_rad)) + (offset_px.y * std::cos(angle_rad))
                                             };
   }

   return moved_px + ((1.0f - hold) * dt_s * velocity_px) - sf::Vector2f{0.0f, lift_px_per_s * dt_s};
}
