#include "playerledge.h"

#include "game/constants.h"

#include <cmath>

namespace
{
//! how far in front of the body a wall may be to count as reachable
constexpr auto wall_reach_px = 20.0f;

//! how far inside the body the rays start, so a wall he touches is found as well
constexpr auto wall_ray_start_px = 4.0f;

//! how far the feet dangle below the ledge while hanging; the hands of the hang pose
//! reach about this far over his feet
constexpr auto hang_drop_px = 70.0f;

//! the hands catch a ledge that passes them on the way down: the corner must lie this far over
//! the feet. the band is as tall as the farthest he falls in a frame, so no corner slips through
constexpr auto hand_reach_lowest_px = 54.0f;
constexpr auto hand_reach_highest_px = 74.0f;

//! how far into the wall the ray looks down for the ledge surface
constexpr auto surface_probe_inset_px = 6.0f;

//! the room the hands need over the ledge; Keen 4 wants the tile over the corner to be empty
constexpr auto free_space_over_ledge_px = 28.0f;

//! how far above the ledge the feet end up after the climb
constexpr auto climb_lift_px = 2.0f;

/// \brief collects the closest part of the level a box2d ray hits.
/// \details only the level itself counts: enemies, platforms and other moving things are not
///          a ledge, so only fixtures of static bodies are reported.
class RayResult : public b2RayCastCallback
{
public:
   float ReportFixture(b2Fixture* fixture, const b2Vec2& point, const b2Vec2& normal, float fraction) override
   {
      if (fixture->IsSensor() || (fixture->GetBody()->GetType() != b2_staticBody))
      {
         return -1.0f;
      }

      _hit = true;
      _point = point;
      _normal = normal;

      return fraction;
   }

   bool _hit{false};
   b2Vec2 _point{0.0f, 0.0f};
   b2Vec2 _normal{0.0f, 0.0f};
};

/// \brief casts a ray through the level, both ends in pixels.
RayResult castRay(const std::shared_ptr<b2World>& world, const sf::Vector2f& from_px, const sf::Vector2f& to_px)
{
   RayResult result;
   world->RayCast(&result, b2Vec2{from_px.x * MPP, from_px.y * MPP}, b2Vec2{to_px.x * MPP, to_px.y * MPP});
   return result;
}
}  // namespace

PlayerLedge::Action PlayerLedge::update(
   const std::shared_ptr<b2World>& world,
   const sf::FloatRect& player_rect_px,
   const sf::Vector2f& player_centre_px,
   bool points_left,
   bool falling,
   const Input& input
)
{
   // as in Keen 4: up or towards the wall pulls him up, down or away from it lets go
   if (_hanging)
   {
      const auto towards_wall = points_left ? input._left_pressed : input._right_pressed;
      const auto away_from_wall = points_left ? input._right_pressed : input._left_pressed;

      if (input._down_pressed || away_from_wall)
      {
         _hanging = false;
         return Action::Release;
      }

      if (input._up_pressed || towards_wall)
      {
         _hanging = false;
         return Action::Climb;
      }

      return Action::Hang;
   }

   // he only grabs while he falls and pushes towards the wall
   const auto pushes_forward = points_left ? input._left_pressed : input._right_pressed;
   if (!falling || !pushes_forward || !findLedge(world, player_rect_px, player_centre_px, points_left))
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
   if (!world)
   {
      return false;
   }

   const auto forward = points_left ? -1.0f : 1.0f;
   const auto front_x_px = points_left ? player_rect_px.position.x : (player_rect_px.position.x + player_rect_px.size.x);
   const auto feet_y_px = player_rect_px.position.y + player_rect_px.size.y;

   const auto ray_from_x_px = front_x_px - forward * wall_ray_start_px;
   const auto ray_to_x_px = front_x_px + forward * wall_reach_px;

   // Keen 4 grabs the corner of a tile that has a wall facing him and a floor on top, with an
   // empty tile over it. the same three checks run against the level's collision here:
   //
   //            free  <- nothing over the corner where the hands go
   //    Keen  +-----  <- the ledge surface, at the height of his hands
   //     ->   | wall  <- a wall face right in front of him, just under the corner
   //
   // 1. the wall: a horizontal ray at the lowest hand height must hit a wall face
   const auto lowest_hand_y_px = feet_y_px - hand_reach_lowest_px;
   const auto wall = castRay(world, {ray_from_x_px, lowest_hand_y_px}, {ray_to_x_px, lowest_hand_y_px});
   if (!wall._hit || (std::abs(wall._normal.x) < 0.7f))
   {
      return false;
   }

   // 2. the ledge: a ray down just inside the wall must find a floor between the hand heights
   const auto wall_x_px = wall._point.x / MPP;
   const auto surface_x_px = wall_x_px + forward * surface_probe_inset_px;
   const auto highest_hand_y_px = feet_y_px - hand_reach_highest_px;
   const auto surface = castRay(world, {surface_x_px, highest_hand_y_px}, {surface_x_px, lowest_hand_y_px});
   if (!surface._hit || (surface._normal.y > -0.7f))
   {
      return false;
   }

   // 3. the room over it: nothing may stand on the ledge where his hands go
   const auto ledge_y_px = surface._point.y / MPP;
   const auto free_y_px = ledge_y_px - free_space_over_ledge_px;
   const auto blocked_over_ledge =
      castRay(world, {ray_from_x_px, free_y_px}, {surface_x_px, free_y_px})._hit ||
      castRay(world, {surface_x_px, free_y_px}, {surface_x_px, ledge_y_px - 1.0f})._hit;
   if (blocked_over_ledge)
   {
      return false;
   }

   // the body centre moves with the feet: hanging drops them below the ledge, climbing lifts them onto it
   const auto hang_shift_px = (ledge_y_px + hang_drop_px) - feet_y_px;
   const auto climb_shift_px = (ledge_y_px - climb_lift_px) - feet_y_px;
   const auto half_width_px = PLAYER_ACTUAL_WIDTH_PX * 0.5f;

   // he hangs right at the wall and stands just past its corner after the climb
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
