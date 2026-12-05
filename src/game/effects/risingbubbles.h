#pragma once

#include "SFML/Graphics.hpp"

#include "game/effects/waterwhirls.h"

#include <cstdint>
#include <memory>
#include <vector>

/// \brief bubbles that rise through water and pop once they leave it. anything under water can release them:
/// the diving player, an underwater explosion, a sinking object.
class RisingBubbles
{
public:
   //!< how far from its center a burst spreads when the caller does not say
   static constexpr float default_spread_px = 24.0f;

   //!< over how long a burst releases its bubbles when the caller does not say
   static constexpr float default_duration_s = 0.3f;

   //!< the bubble frames in the player sprite sheet, largest first
   enum class Size
   {
      Large,
      Medium,
      Small,
      Tiny,
   };

   /// \brief loads the texture that holds the bubble frames.
   RisingBubbles();

   /// \brief releases one bubble after a delay.
   /// \param position_px where the bubble appears, in pixels.
   /// \param velocity_px its velocity in pixels per second.
   /// \param size which bubble frame it shows.
   /// \param delay_s how long it waits before it appears.
   void spawn(const sf::Vector2f& position_px, const sf::Vector2f& velocity_px, Size size, float delay_s);

   /// \brief releases a cloud of bubbles of all sizes that rise at different speeds.
   /// \param center_px center of the cloud, in pixels.
   /// \param count number of bubbles.
   /// \param spread_px the bubbles appear up to this far from the center, in pixels.
   /// \param duration_s most bubbles come out at once, the rest trail off over this time.
   void burst(const sf::Vector2f& center_px, int32_t count, float spread_px, float duration_s);

   /// \brief moves the bubbles and pops those that left the water.
   /// \param dt elapsed frame time.
   void update(const sf::Time& dt);

   /// \brief draws the bubbles whose delay is over.
   /// \param target render target.
   /// \param states render states, e.g. carrying the level view.
   void draw(sf::RenderTarget& target, sf::RenderStates states = {}) const;

   /// \brief the whirls that carry the bubbles round.
   /// \return the whirls, to start new ones.
   WaterWhirls& getWhirls();

private:
   struct Bubble
   {
      std::unique_ptr<sf::Sprite> _sprite;
      sf::Vector2f _position_px;
      sf::Vector2f _velocity_px;
      float _delay_s = 0.0f;
      float _alive_s = 0.0f;
      bool _popped = false;
   };

   std::vector<Bubble> _bubbles;
   std::shared_ptr<sf::Texture> _texture;
   WaterWhirls _whirls;  //!< stir the water the bubbles rise through
};
