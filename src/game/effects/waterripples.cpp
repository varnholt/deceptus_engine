#include "waterripples.h"

void WaterRipples::add(const sf::Vector2f& pos_px, float strength)
{
   if (_ripples.size() == max_count)
   {
      _ripples.erase(_ripples.begin());
   }

   _ripples.push_back({pos_px, strength});
}

void WaterRipples::update(const sf::Time& dt)
{
   for (auto& ripple : _ripples)
   {
      ripple._age_s += dt.asSeconds();
   }

   std::erase_if(_ripples, [](const auto& ripple) { return ripple._age_s > duration_s; });
}

const std::vector<WaterRipples::Ripple>& WaterRipples::getRipples() const
{
   return _ripples;
}
