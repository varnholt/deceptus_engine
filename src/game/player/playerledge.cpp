#include "playerledge.h"

#include "game/constants.h"
#include "game/player/playerregistry.h"

namespace
{
//! how far in front of the body a wall has to be to count as reachable
constexpr auto wall_reach_px = 10.0f;

//! how far inside the wall the downward ray is cast, so it hits the ledge surface
constexpr auto ledge_probe_offset_px = 6.0f;

//! the downward ray starts this far over the chest to find a ledge out of reach above
constexpr auto ledge_ray_start_px = 120.0f;

//! the ledge has to sit between these two heights over the player's feet, near his hands
constexpr auto ledge_min_height_px = 40.0f;
constexpr auto ledge_max_height_px = 86.0f;

//! how far the feet dangle below the ledge while hanging; the hands reach the ledge at about 70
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
      _fraction = fraction;

      return fraction;
   }

   bool _hit{false};
   b2Vec2 _point{0.0f, 0.0f};
   float _fraction{1.0f};

private:
   const b2Body* _ignore{nullptr};
};

sf::Vector2f toPx(const b2Vec2& point)
{
   return {point.x / MPP, point.y / MPP};
}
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
   if (!player_body)
   {
      return false;
   }

   const auto forward = points_left ? -1.0f : 1.0f;
   const auto front_x_px = (points_left ? player_rect_px.position.x : player_rect_px.position.x + player_rect_px.size.x);
   const auto chest_y_px = player_rect_px.position.y + 12.0f;
   const auto feet_y_px = player_rect_px.position.y + player_rect_px.size.y;

   // is there a wall right in front of him?
   RayResult wall(player_body);
   world->RayCast(
      &wall,
      b2Vec2{front_x_px * MPP, chest_y_px * MPP},
      b2Vec2{(front_x_px + forward * wall_reach_px) * MPP, chest_y_px * MPP}
   );

   if (!wall._hit)
   {
      return false;
   }

   // where does that wall end? the first fixture below the chest height is its top
   const auto probe_x_px = toPx(wall._point).x + forward * ledge_probe_offset_px;

   RayResult top(player_body);
   world->RayCast(
      &top,
      b2Vec2{probe_x_px * MPP, (chest_y_px - ledge_ray_start_px) * MPP},
      b2Vec2{probe_x_px * MPP, (feet_y_px + hang_drop_px) * MPP}
   );

   if (!top._hit)
   {
      return false;
   }

   const auto ledge_y_px = toPx(top._point).y;
   const auto height_over_feet_px = feet_y_px - ledge_y_px;

   if ((height_over_feet_px < ledge_min_height_px) || (height_over_feet_px > ledge_max_height_px))
   {
      return false;
   }

   // the body centre moves with the feet: hanging drops them below the ledge, climbing lifts them onto it
   const auto hang_shift_px = (ledge_y_px + hang_drop_px) - feet_y_px;
   const auto climb_shift_px = (ledge_y_px - climb_lift_px) - feet_y_px;
   const auto wall_x_px = toPx(wall._point).x;
   const auto half_width_px = PLAYER_ACTUAL_WIDTH_PX * 0.5f;

   _hang_position_px = {wall_x_px - forward * half_width_px, player_centre_px.y + hang_shift_px};
   _climb_position_px = {wall_x_px + forward * (half_width_px + 2.0f), player_centre_px.y + climb_shift_px};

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
