#ifndef WATERBUBBLES_H
#define WATERBUBBLES_H

#include "SFML/Graphics.hpp"

#include "game/effects/risingbubbles.h"

#include <cstdint>

/// \brief lets the player release bubbles while underwater: a splash when diving in, then now and then from the head.
class WaterBubbles
{
public:
   /// \brief loads the bubble sample.
   WaterBubbles();

   /// \brief per-frame player context used to decide when and where bubbles should spawn.
   struct WaterBubbleInput
   {
      bool _player_in_water = false;
      bool _player_pointing_right = false;
      sf::FloatRect _player_rect;
   };

   /// \brief draws bubbles whose startup delay already elapsed.
   /// \param target render target.
   /// \param normal normal-map render target, currently unused by this effect.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal);

   /// \brief advances bubble spawning, movement, and removal based on player water state.
   /// \param dt elapsed frame time since the previous update.
   /// \param input current player water state and bounding rectangle.
   void update(const sf::Time& dt, const WaterBubbleInput& input);

private:
   /// \brief emits periodic rising bubbles near the player's head region while submerged.
   /// \param input current player water state and bounding rectangle.
   void spawnBubblesFromHead(const WaterBubbleInput& input);

   /// \brief emits burst bubbles for several frames after entering water.
   /// \param input current player water state and bounding rectangle.
   void spawnSplashBubbles(const WaterBubbleInput& input);

   RisingBubbles _bubbles;
   WaterBubbleInput _previous_input;

   float _duration_since_last_bubbles_s = 0.0f;
   float _delay_between_spawn_variation_s = 1.0f;
   float _delay_between_spawn_min_s = 4.0f;

   int32_t _dive_frames_left = 0;
};

#endif  // WATERBUBBLES_H
