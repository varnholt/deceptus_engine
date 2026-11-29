#include "extrawrapper.h"

#include "game/level/levelregistry.h"
#include "game/mechanisms/extra.h"
#include "game/mechanisms/portal.h"

std::shared_ptr<Extra> ExtraWrapper::spawnExtra(const std::string& id, sf::Vector2f offset)
{
   const auto extras = LevelRegistry::getCurrent()->getMechanismRegistry().getExtras();

   std::shared_ptr<Portal> nearby_portal;

   for (const auto& tmp : extras)
   {
      auto extra = std::dynamic_pointer_cast<Extra>(tmp);
      if (extra->_name == id)
      {
         extra->spawn(offset);
         return extra;
      }
   }
   return nullptr;
}

std::shared_ptr<Extra> ExtraWrapper::spawnExtraAt(const std::string& id, sf::Vector2f centre_px)
{
   const auto extras = LevelRegistry::getCurrent()->getMechanismRegistry().getExtras();

   for (const auto& tmp : extras)
   {
      auto extra = std::dynamic_pointer_cast<Extra>(tmp);
      if (extra->_name == id)
      {
         const auto rect_px = extra->getBoundingBoxPx().value();
         extra->spawn(centre_px - (rect_px.position + rect_px.size * 0.5f));
         return extra;
      }
   }
   return nullptr;
}
