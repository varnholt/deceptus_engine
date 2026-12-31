#include "reflectionpicture.h"

#include "framework/tools/sfmlcompat.h"
#include "game/level/luainterface.h"
#include "game/level/luanode.h"
#include "game/player/player.h"
#include "game/player/playerregistry.h"

namespace
{
void copyTexture(sf::Texture& destination, const sf::Texture& source)
{
   // vrsfml reports a failed copy and logs the reason itself, vanilla sfml returns nothing
   static_cast<void>(destination.update(source));
}

// an enemy's bounds are where its hitboxes were set, not where it has walked since, so the view needs a wide margin
constexpr auto enemy_margin_px = 512.0f;

bool isNear(LuaNode& enemy, const sf::FloatRect& view_rect_px)
{
   const sf::Vector2f margin_px{enemy_margin_px, enemy_margin_px};
   const sf::FloatRect near_px{view_rect_px.position - margin_px, view_rect_px.size + (margin_px * 2.0f)};
   const auto bounds_px = enemy.getBoundingBoxPx();
   return !bounds_px.has_value() || sfcompat::findIntersection(near_px, bounds_px.value()).has_value();
}

void drawCharacters(sf::RenderTarget& target, const sf::View& view, const sf::RenderStates& states)
{
   const sf::FloatRect view_rect_px{sfcompat::getViewCenter(view) - (sfcompat::getViewSize(view) * 0.5f), sfcompat::getViewSize(view)};
   for (const auto& enemy : LuaInterface::instance().getObjectList())
   {
      if (isNear(*enemy, view_rect_px))
      {
         enemy->drawFigure(target, states);
      }
   }

   std::static_pointer_cast<Player>(PlayerRegistry::getFirst())->drawFigure(target, states);
}
}  // namespace

std::shared_ptr<ReflectionPicture> ReflectionPicture::getShared()
{
   static std::weak_ptr<ReflectionPicture> shared_picture;
   auto picture = shared_picture.lock();
   if (!picture)
   {
      picture = std::make_shared<ReflectionPicture>();
      shared_picture = picture;
   }

   return picture;
}

void ReflectionPicture::startFrame()
{
   _is_current = false;
}

std::expected<void, std::string> ReflectionPicture::capture(sf::RenderTarget& target, const sf::View& view)
{
   if (_is_current)
   {
      return {};
   }

   auto* picture = dynamic_cast<sf::RenderTexture*>(&target);
   if (picture == nullptr)
   {
      return std::unexpected("reflections need the level to be drawn to a texture");
   }

   resize(picture->getSize());
   if (!_picture || !_characters || !_characters_target)
   {
      return std::unexpected("the graphics device refused the textures for reflections");
   }

   picture->display();
   copyTexture(*_picture, picture->getTexture());

   _characters_target->clear(sf::Color::Transparent);
#ifdef DECEPTUS_VRSFML
   drawCharacters(*_characters_target, view, sf::RenderStates{.view = view});
#else
   _characters_target->setView(view);
   drawCharacters(*_characters_target, view, sf::RenderStates{});
#endif
   _characters_target->display();
   copyTexture(*_characters, _characters_target->getTexture());
   _is_current = true;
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
