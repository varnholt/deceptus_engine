#include "waterbubbles.h"

#include "audio/audio.h"

#include <algorithm>
#include <cstdlib>

namespace
{

constexpr auto center_offset_px = 10;
const auto head_offset_percent = 0.66f;
constexpr auto velocity_scale = 100.0f;
constexpr auto bubble_count_spawn_max = 10;
constexpr auto bubble_count_dive_max = 10;
constexpr auto bubble_count_dive_frames = 40;
constexpr auto bubble_delay_max_s = 0.3f;

float frand(float min = 0.0f, float max = 1.0f)
{
   const auto val = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
   return min + val * (max - min);
}

//! the player breathes out the three smaller bubble sizes
RisingBubbles::Size randomBreathSize()
{
   return static_cast<RisingBubbles::Size>(1 + std::rand() % static_cast<int32_t>(RisingBubbles::Size::Tiny));
}

}  // namespace

WaterBubbles::WaterBubbles()
{
   Audio::getInstance().addSample("underwater_bubbles.ogg");
}

void WaterBubbles::draw(sf::RenderTarget& target, sf::RenderTarget& /*normal*/)
{
   _bubbles.draw(target);
}

//
//                        head
//                      | area |
//        +-------------+------+
//        |             |xxxxxx|
//        |             |xxxxxx|
//        +-------------+------+
//

void WaterBubbles::spawnSplashBubbles(const WaterBubbleInput& input)
{
   const auto error_offset_x_px = input._player_pointing_right ? 0 : -12;
   for (auto i = 0; i < bubble_count_dive_max; i++)
   {
      // not really correct:
      // the player rect does not change when the player is in the water, it should actually be rotated
      const sf::Vector2f pos_px = {
         input._player_rect.position.x + frand(0.0f, input._player_rect.size.y) + error_offset_x_px,
         input._player_rect.position.y + frand(0.0f, input._player_rect.size.x * 1.5f)
      };

      const sf::Vector2f vel_px = {0.0f, -velocity_scale * frand(0.5f, 1.0f)};

      _bubbles.spawn(pos_px, vel_px, randomBreathSize(), frand(0.0f, bubble_delay_max_s));
   }

   _dive_frames_left--;
}

void WaterBubbles::spawnBubblesFromHead(const WaterBubbleInput& input)
{
   Audio::getInstance().playSample(Audio::PlayInfo{"underwater_bubbles.ogg"});

   const auto spawn_bubble_count = std::max(bubble_count_spawn_max / 3, std::rand() % bubble_count_spawn_max);

   for (auto i = 0; i < spawn_bubble_count; i++)
   {
      const auto range_right_px = head_offset_percent * input._player_rect.size.x +
                                  frand(0.0f, (1.0f - head_offset_percent) * input._player_rect.size.x) + center_offset_px;
      const auto range_left_px = frand(0.0f, (1.0f - head_offset_percent) * input._player_rect.size.x) - center_offset_px;
      const auto bubble_pos_x_px = input._player_rect.position.x + (input._player_pointing_right ? range_right_px : range_left_px);

      const sf::Vector2f pos_px = {bubble_pos_x_px, input._player_rect.position.y};
      const sf::Vector2f vel_px = {0.0f, -velocity_scale * frand(0.5f, 1.0f)};

      _bubbles.spawn(pos_px, vel_px, randomBreathSize(), frand(0.0f, bubble_delay_max_s));
   }
}

void WaterBubbles::update(const sf::Time& dt, const WaterBubbleInput& input)
{
   const auto was_in_water = _previous_input._player_in_water;

   if (!was_in_water && input._player_in_water)
   {
      _dive_frames_left = bubble_count_dive_frames;
   }

   if (_dive_frames_left > 0)
   {
      spawnSplashBubbles(input);
   }

   if (input._player_in_water)
   {
      _duration_since_last_bubbles_s += dt.asSeconds();
   }

   if (_duration_since_last_bubbles_s > _delay_between_spawn_min_s + _delay_between_spawn_variation_s)
   {
      _duration_since_last_bubbles_s = 0.0f;
      _delay_between_spawn_variation_s = frand();
      spawnBubblesFromHead(input);
   }

   _bubbles.update(dt);

   _previous_input = input;
}
