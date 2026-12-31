#include "reflectionpicture.h"

#include "framework/tools/sfmlcompat.h"

namespace
{
void copyTexture(sf::Texture& destination, const sf::Texture& source)
{
   // vrsfml reports a failed copy and logs the reason itself, vanilla sfml returns nothing
   static_cast<void>(destination.update(source));
}
}  // namespace

std::expected<void, std::string>
ReflectionPicture::capture(sf::RenderTexture& picture, const sf::View& view, const DrawCharacters& draw_characters)
{
   resize(picture.getSize());
   if (!_picture || !_characters || !_characters_target)
   {
      return std::unexpected("the graphics device refused the textures for reflections");
   }

   picture.display();
   copyTexture(*_picture, picture.getTexture());

   _characters_target->clear(sf::Color::Transparent);
#ifdef DECEPTUS_VRSFML
   draw_characters(*_characters_target, sf::RenderStates{.view = view});
#else
   _characters_target->setView(view);
   draw_characters(*_characters_target, sf::RenderStates{});
#endif
   _characters_target->display();
   copyTexture(*_characters, _characters_target->getTexture());
   return {};
}

const sf::Texture& ReflectionPicture::getPicture() const
{
   return *_picture;
}

const sf::Texture& ReflectionPicture::getCharacters() const
{
   return *_characters;
}

void ReflectionPicture::resize(const sf::Vector2u& size)
{
   if (_characters_target && (_characters_target->getSize() == size))
   {
      return;
   }

   _picture = sfcompat::createTexture(size);
   _characters = sfcompat::createTexture(size);
   _characters_target = sfcompat::createRenderTexture(size);
}
