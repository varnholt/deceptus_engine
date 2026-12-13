#include "playerledge.h"

#include "game/constants.h"
#include "game/player/playerregistry.h"

#include <array>

namespace
{
//! how far in front of the body a wall may be to count as reachable
constexpr auto wall_reach_px = 20.0f;

//! how far inside the body the rays start, so a wall he touches is found as well
constexpr auto wall_ray_start_px = 4.0f;

//! the heights over the player's feet at which the wall is probed; a wall that still
//! reaches the topmost probe is too tall to grab
constexpr std::array<float, 6> probe_heights_px{24.0f, 34.0f, 44.0f, 54.0f, 64.0f, 74.0f};

//! how far over the last hit the ledge surface sits, half of the probe distance
constexpr auto ledge_surface_offset_px = 5.0f;

//! how far the feet dangle below the ledge while hanging; the hands of the hang pose
//! reach about this far over his feet
constexpr auto hang_drop_px = 70.0f;

//! how far above the ledge the feet end up after the climb
constexpr auto climb_lift_px = 2.0f;

/// \brief collects the first non-sensor fixture a box2d ray hits.
class RayResult : public b2RayCastCallback
{
public:
   explicit RayResult(const b2Body* ignore) : _ignore(ignore) {}

   float ReportFixture(b2Fixture* fixture, const b2Vec2& point, const b2Vec2&, float fraction) override
   {
      if (fixture->IsSensor() || (fixture->GetBody() == _ignore))
      {
         return -1.0f;
      }

      _hit = true;
      _point = point;

      return fraction;
   }

   bool _hit{false};
   b2Vec2 _point{0.0f, 0.0f};

private:
   const b2Body* _ignore{nullptr};
};
}  // namespace

PlayerLedge::Action PlayerLedge::update(
   const std::shared_ptr<b2World>& world,
   const sf::FloatRect& player_rect_px,
   const sf::Vector2f& player_centre_px,
   bool points_left,
   bool in_air,
   bool up_pressed,
   bool down_pressed
)
{
   if (_hanging)
   {
      if (down_pressed)
      {
         _hanging = false;
         return Action::Release;
      }

      if (up_pressed)
      {
         _hanging = false;
         return Action::Climb;
      }

      return Action::Hang;
   }

   if (!in_air || !findLedge(world, player_rect_px, player_centre_px, points_left))
   {
      return Action::None;
   }

   _hanging = true;
   return Action::Hang;
}

bool PlayerLedge::findLedge(
   const std::shared_ptr<b2World>& world,
   const sf::FloatRect& player_rect_px,
   const sf::Vector2f& player_centre_px,
   bool points_left
)
{
   const auto& player_body = PlayerRegistry::getFirst()->getBody();
   if (!player_body || !world)
   {
      return false;
   }

   const auto forward = points_left ? -1.0f : 1.0f;
   const auto front_x_px = points_left ? player_rect_px.position.x : (player_rect_px.position.x + player_rect_px.size.x);
   const auto feet_y_px = player_rect_px.position.y + player_rect_px.size.y;

   const auto ray_from_px = front_x_px - forward * wall_ray_start_px;
   const auto ray_to_px = front_x_px + forward * wall_reach_px;

   // probe the wall face at hand height, from low to high. the highest probe that still
   // hits a wall is the height where the wall ends, so the ledge sits just over it
   auto ledge_y_px = feet_y_px;
   auto wall_reaches_too_high = false;

   for (const auto height_px : probe_heights_px)
   {
      RayResult probe(player_body);
      world->RayCast(
         &probe,
         b2Vec2{ray_from_px * MPP, (feet_y_px - height_px) * MPP},
         b2Vec2{ray_to_px * MPP, (feet_y_px - height_px) * MPP}
      );

      if (probe._hit)
      {
         ledge_y_px = feet_y_px - height_px - ledge_surface_offset_px;
         wall_reaches_too_high = (height_px == probe_heights_px.back());
      }
   }

   // a wall that is still solid above the highest probe has no reachable ledge
   if (wall_reaches_too_high || (ledge_y_px >= feet_y_px))
   {
      return false;
   }

   const auto height_over_feet_px = feet_y_px - ledge_y_px;
   if (height_over_feet_px < probe_heights_px.front())
   {
      return false;
   }

   // the body centre moves with the feet: hanging drops them below the ledge, climbing lifts them onto it
   const auto hang_shift_px = (ledge_y_px + hang_drop_px) - feet_y_px;
   const auto climb_shift_px = (ledge_y_px - climb_lift_px) - feet_y_px;
   const auto half_width_px = PLAYER_ACTUAL_WIDTH_PX * 0.5f;

   _hang_position_px = {front_x_px - forward * half_width_px, player_centre_px.y + hang_shift_px};
   _climb_position_px = {front_x_px + forward * (half_width_px + 2.0f), player_centre_px.y + climb_shift_px};

   return true;
}

bool PlayerLedge::isHanging() const
{
   return _hanging;
}

void PlayerLedge::reset()
{
   _hanging = false;
}

const sf::Vector2f& PlayerLedge::getHangPositionPx() const
{
   return _hang_position_px;
}

const sf::Vector2f& PlayerLedge::getClimbPositionPx() const
{
   return _climb_position_px;
}
