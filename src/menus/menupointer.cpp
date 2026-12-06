#include "menupointer.h"

#include <cmath>

#include "framework/tools/sfmlcompat.h"
#include "game/io/texturepool.h"

namespace
{
const auto pointer_texture_path = "data/sprites/menu_pointer.png";
}

void MenuPointer::initialize()
{
   _texture = TexturePool::getInstance().get(pointer_texture_path);
}

void MenuPointer::moveTo(const sf::Vector2f& position)
{
   _position = position;
   _visible = true;
}

void MenuPointer::hide()
{
   _visible = false;
}

const sf::Vector2f& MenuPointer::getPosition() const
{
   return _position;
}

bool MenuPointer::isVisible() const
{
   return _visible;
}

void MenuPointer::draw(sf::RenderTarget& target, const sf::RenderStates& states) const
{
   if (!_visible || !_texture)
   {
      return;
   }

   const auto size = _texture->getSize();
   const sf::Vector2f whole_pixel_position{std::floor(_position.x), std::floor(_position.y)};

   auto pointer_states = states;
   pointer_states.blendMode = sf::BlendAlpha;
   sfcompat::drawTextureRegion(
      target,
      *_texture,
      sf::IntRect{{0, 0}, {static_cast<int32_t>(size.x), static_cast<int32_t>(size.y)}},
      whole_pixel_position,
      {1.0f, 1.0f},
      sf::Color::White,
      pointer_states
   );
}
