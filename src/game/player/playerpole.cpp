#include "playerpole.h"

#include "game/constants.h"
#include "game/level/gamemechanismregistry.h"
#include "game/level/levelregistry.h"
#include "game/mechanisms/climbpole.h"

namespace
{
//! Keen 4 climbs a pole at about three tiles a second and slides down three times as fast
constexpr auto climb_speed_px_per_s = 96.0f;
constexpr auto slide_speed_px_per_s = 288.0f;

//! the original waits 19 tics after a jump before a pole can be grabbed again
constexpr auto grab_cooldown_s = 0.27f;

//! up grabs a pole at the height of his hands, down one just below his feet
constexpr auto hands_below_top_px = 12.0f;
constexpr auto below_feet_px = 16.0f;

//! how far under his feet a floor may be to step onto it
constexpr auto floor_reach_px = 6.0f;

/// \brief tells whether there is a level floor right under a point.
class FloorRay : public b2RayCastCallback
{
public:
   float ReportFixture(b2Fixture* fixture, const b2Vec2&, const b2Vec2& normal, float fraction) override
   {
      if (fixture->IsSensor() || (fixture->GetBody()->GetType() != b2_staticBody) || (normal.y > -0.7f))
      {
         return -1.0f;
      }

      _hit = true;
      return fraction;
   }

   bool _hit{false};
};

bool hasFloorBelow(const std::shared_ptr<b2World>& world, float x_px, float feet_px)
{
   FloorRay ray;
   world->RayCast(&ray, b2Vec2{x_px * MPP, (feet_px - 2.0f) * MPP}, b2Vec2{x_px * MPP, (feet_px + floor_reach_px) * MPP});
   return ray._hit;
}
}  // namespace

void PlayerPole::update(
   const std::shared_ptr<b2World>& world,
   const sf::FloatRect& player_rect_px,
   bool on_ground,
   bool jumping,
   const Input& input,
   float dt_s
)
{
   if (!_pole_px.has_value())
   {
      _cooldown_s = std::max(0.0f, _cooldown_s - dt_s);
      if (_cooldown_s > 0.0f)
      {
         return;
      }

      const auto centre_x_px = player_rect_px.position.x + player_rect_px.size.x * 0.5f;
      const auto top_px = player_rect_px.position.y;
      const auto feet_px = player_rect_px.position.y + player_rect_px.size.y;

      std::optional<sf::FloatRect> pole_px;
      if (input._up_pressed)
      {
         pole_px = findPole({centre_x_px, top_px + hands_below_top_px});
      }
      else if (input._down_pressed && on_ground)
      {
         pole_px = findPole({centre_x_px, feet_px + below_feet_px});
      }

      if (pole_px.has_value())
      {
         attach(*pole_px, player_rect_px);
      }

      return;
   }

   if (jumping)
   {
      release();
      return;
   }

   const auto& pole_px = *_pole_px;
   const auto feet_px = _centre_px.y + _half_height_px;

   // a step to the side leaves the pole where he stands on a floor
   if ((input._left_pressed || input._right_pressed) && world && hasFloorBelow(world, _centre_px.x, feet_px))
   {
      release();
      return;
   }

   if (input._up_pressed)
   {
      // the hands stay on the pole: at its upper end he stops and holds on
      const auto highest_centre_px = pole_px.position.y + _half_height_px;
      _centre_px.y = std::max(highest_centre_px, _centre_px.y - climb_speed_px_per_s * dt_s);
      _motion = (_centre_px.y > highest_centre_px) ? Motion::Climb : Motion::Hold;
   }
   else if (input._down_pressed)
   {
      _centre_px.y += slide_speed_px_per_s * dt_s;
      _motion = Motion::Slide;

      // past the lower end he lets go, with his feet at the pole's end so he does not end up in a floor
      const auto pole_bottom_px = pole_px.position.y + pole_px.size.y;
      if (_centre_px.y + _half_height_px > pole_bottom_px)
      {
         _centre_px.y = pole_bottom_px - _half_height_px;
         release();
      }
   }
   else
   {
      _motion = Motion::Hold;
   }
}

std::optional<sf::FloatRect> PlayerPole::findPole(const sf::Vector2f& point_px) const
{
   const auto& level = LevelRegistry::getCurrent();
   if (!level)
   {
      return std::nullopt;
   }

   for (const auto& mechanism : level->getMechanismRegistry().getClimbPoles())
   {
      const auto pole = std::dynamic_pointer_cast<ClimbPole>(mechanism);
      if (!pole)
      {
         continue;
      }

      const auto rect_px = pole->getBoundingBoxPx();
      if (rect_px.has_value() && rect_px->contains(point_px))
      {
         return rect_px;
      }
   }

   return std::nullopt;
}

void PlayerPole::attach(const sf::FloatRect& pole_px, const sf::FloatRect& player_rect_px)
{
   _pole_px = pole_px;
   _motion = Motion::Hold;
   _half_height_px = player_rect_px.size.y * 0.5f;
   _centre_px = {pole_px.position.x + pole_px.size.x * 0.5f, player_rect_px.position.y + _half_height_px};
}

void PlayerPole::release()
{
   _pole_px.reset();
   _motion = Motion::None;
   _cooldown_s = grab_cooldown_s;
}

bool PlayerPole::isAttached() const
{
   return _pole_px.has_value();
}

PlayerPole::Motion PlayerPole::getMotion() const
{
   return _motion;
}

const sf::Vector2f& PlayerPole::getCentrePx() const
{
   return _centre_px;
}

void PlayerPole::reset()
{
   _pole_px.reset();
   _motion = Motion::None;
   _cooldown_s = 0.0f;
}
