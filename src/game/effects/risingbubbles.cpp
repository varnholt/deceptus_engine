#include "risingbubbles.h"

#include "game/io/texturepool.h"
#include "game/level/atmosphere.h"
#include "game/level/levelregistry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <utility>

namespace
{

constexpr auto bubble_size_px = 24;
constexpr auto bubble_origin_px = bubble_size_px * 0.5f;

//! a burst's bubbles rise between these speeds, so the cloud stretches out on its way up
constexpr auto burst_rise_speed_min_px_per_s = 40.0f;
constexpr auto burst_rise_speed_max_px_per_s = 110.0f;
constexpr auto burst_drift_max_px_per_s = 20.0f;

//! one in this many bubbles of a burst is a large one, the rest share the smaller sizes
constexpr auto burst_large_share_divisor = 2;

//! the bubble frames in the player sprite sheet, in the order of RisingBubbles::Size
constexpr std::array<sf::Vector2i, 4> bubble_frames_px{
   sf::Vector2i{576, 936},
   sf::Vector2i{600, 936},
   sf::Vector2i{624, 936},
   sf::Vector2i{648, 936},
};

float randomBetween(float min, float max)
{
   const auto unit = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
   return min + unit * (max - min);
}

}  // namespace

RisingBubbles::RisingBubbles() : _texture(TexturePool::getInstance().get("data/sprites/player.png"))
{
}

void RisingBubbles::spawn(const sf::Vector2f& position_px, const sf::Vector2f& velocity_px, Size size, float delay_s)
{
   const auto& frame_px = bubble_frames_px[static_cast<size_t>(size)];

   Bubble bubble;
#ifdef DECEPTUS_VRSFML
   bubble._sprite = std::make_unique<sf::Sprite>();
   bubble._sprite->textureRect = sf::FloatRect{
      {static_cast<float>(frame_px.x), static_cast<float>(frame_px.y)},
      {static_cast<float>(bubble_size_px), static_cast<float>(bubble_size_px)}
   };
   bubble._sprite->origin = {bubble_origin_px, bubble_origin_px};
   bubble._sprite->position = position_px;
#else
   bubble._sprite = std::make_unique<sf::Sprite>(*_texture);
   bubble._sprite->setTextureRect(sf::IntRect{frame_px, {bubble_size_px, bubble_size_px}});
   bubble._sprite->setOrigin({bubble_origin_px, bubble_origin_px});
   bubble._sprite->setPosition(position_px);
#endif
   bubble._position_px = position_px;
   bubble._velocity_px = velocity_px;
   bubble._delay_s = delay_s;

   _bubbles.push_back(std::move(bubble));
}

void RisingBubbles::burst(const sf::Vector2f& center_px, int32_t count, float spread_px, float duration_s)
{
   for (auto i = 0; i < count; i++)
   {
      // uniform over the disc rather than crowded at its center
      const auto angle = randomBetween(0.0f, 2.0f * std::numbers::pi_v<float>);
      const auto distance_px = spread_px * std::sqrt(randomBetween(0.0f, 1.0f));
      const sf::Vector2f offset_px{std::cos(angle) * distance_px, std::sin(angle) * distance_px};

      const sf::Vector2f velocity_px{
         randomBetween(-burst_drift_max_px_per_s, burst_drift_max_px_per_s),
         -randomBetween(burst_rise_speed_min_px_per_s, burst_rise_speed_max_px_per_s)
      };

      const auto size = (std::rand() % burst_large_share_divisor == 0)
                           ? Size::Large
                           : static_cast<Size>(1 + std::rand() % static_cast<int32_t>(Size::Tiny));

      // most bubbles come out at once, the rest trail off over the duration
      const auto release = randomBetween(0.0f, 1.0f);
      spawn(center_px + offset_px, velocity_px, size, duration_s * release * release);
   }
}

void RisingBubbles::update(const sf::Time& dt)
{
   const auto& atmosphere = LevelRegistry::getCurrent()->getAtmosphere();

   for (auto& bubble : _bubbles)
   {
      bubble._alive_s += dt.asSeconds();
      if (bubble._alive_s < bubble._delay_s)
      {
         continue;
      }

      bubble._position_px = _whirls.move(bubble._position_px, bubble._velocity_px, dt.asSeconds());
#ifdef DECEPTUS_VRSFML
      bubble._sprite->position = bubble._position_px;
#else
      bubble._sprite->setPosition(bubble._position_px);
#endif

      if (atmosphere.getTileForPosition(bubble._position_px) != AtmosphereTileWaterFull)
      {
         bubble._popped = true;
      }
   }

   std::erase_if(_bubbles, [](const auto& bubble) { return bubble._popped; });
   _whirls.update(dt.asSeconds());
}

WaterWhirls& RisingBubbles::getWhirls()
{
   return _whirls;
}

void RisingBubbles::draw(sf::RenderTarget& target, sf::RenderStates states) const
{
   states.texture = _texture.get();

   for (const auto& bubble : _bubbles)
   {
      // bubbles still waiting for their delay are not drawn yet
      if (bubble._alive_s < bubble._delay_s)
      {
         continue;
      }

      target.draw(*bubble._sprite, states);
   }
}
