#include "homingprojectile.h"

#include "game/player/playerregistry.h"

#include "box2d/box2d.h"

#include <algorithm>
#include <cmath>

HomingProjectile::HomingProjectile(const ProjectileHoming& homing) : _homing(homing)
{
}

void HomingProjectile::updateFlight(const sf::Time& dt)
{
   if (!_body || _hit_something || _scheduled_for_removal)
   {
      return;
   }

   const auto elapsed_s = getTimeAlive().asSeconds();
   if (elapsed_s >= _homing._lifetime_s)
   {
      setScheduledForRemoval(true);
      return;
   }

   if (elapsed_s < _homing._free_flight_s)
   {
      return;
   }

   // after the hunt it flies straight on: a short hunt locks on once, and a player who keeps moving lets it pass
   _body->SetGravityScale(0.0f);
   if (elapsed_s >= (_homing._free_flight_s + _homing._hunt_s))
   {
      return;
   }

   const auto player = PlayerRegistry::getFirst();
   if (!player || !player->getBody())
   {
      return;
   }

   // a rocket now: no gravity, a fixed speed, and a limited turn towards the player, so one who keeps moving can
   // outrun or outturn it
   const auto to_player = player->getBody()->GetPosition() - _body->GetPosition();
   const auto velocity = _body->GetLinearVelocity();
   const auto heading = std::atan2(velocity.y, velocity.x);
   const auto wanted = std::atan2(to_player.y, to_player.x);
   const auto turn = std::remainder(wanted - heading, 2.0f * b2_pi);
   const auto max_turn = _homing._turn_rate_rad_s * dt.asSeconds();
   const auto new_heading = heading + std::clamp(turn, -max_turn, max_turn);
   _body->SetLinearVelocity({std::cos(new_heading) * _homing._speed_m_s, std::sin(new_heading) * _homing._speed_m_s});
}
