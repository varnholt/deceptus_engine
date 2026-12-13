#include "health.h"

#include <iostream>

using json = nlohmann::json;

void Health::reset()
{
   // Keen has a single hit point: any hit costs a life
   _health = _health_max;
   _stamina = 1.0f;
}

void Health::addHealth(int32_t health)
{
   _health += health;

   if (_health > _health_max)
   {
      _health = _health_max;
   }
}

void Health::update(const sf::Time& dt)
{
   // static int32_t tick = 0;
   // tick++;
   // if (tick % 10 == 0)
   // {
   //    std::cout << _stamina << std::endl;
   // }

   constexpr auto stamina_charge_factor = 1.0f;
   constexpr auto stamina_drain_factor = 1.0f;

   if (_stamina_drains != 0)
   {
      _stamina -= stamina_drain_factor * dt.asSeconds();
      _stamina = std::max(_stamina, 0.0f);
   }
   else
   {
      _stamina += stamina_charge_factor * dt.asSeconds();
      _stamina = std::min(_stamina, 1.0f);
   }
}

void Health::addStaminaDrain(StaminaDrain drain)
{
   _stamina_drains |= static_cast<int32_t>(drain);
}

void Health::removeStaminaDrain(StaminaDrain drain)
{
   _stamina_drains &= ~static_cast<int32_t>(drain);
}

bool Health::hasFullStamina() const
{
   return _stamina > 0.999f;
}

void to_json(nlohmann::json& j, const Health& d)
{
   j = json{
      {"lives", d._life_count},
      {"health", d._health},
      {"health_max", d._health_max},
   };
}

void from_json(const nlohmann::json& j, Health& d)
{
   // only the lives survive a reload. the health maximum belongs to the game's own rules, so a
   // save written with another maximum must not bring it back
   d._life_count = j.value("lives", d._life_count);
   d._health_max = Health{}._health_max;
   d._health = d._health_max;
}
