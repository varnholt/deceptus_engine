#include "keendoor.h"

#include <array>

#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "game/io/valuereader.h"
#include "game/level/levelscript.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"
#include "game/player/playercontrols.h"
#include "game/player/playerregistry.h"

namespace
{
static constexpr std::array door_properties{
   PropertyInfo{.name = "destination_x_px", .type = "int", .default_value = int32_t{0}},
   PropertyInfo{.name = "destination_y_px", .type = "int", .default_value = int32_t{0}},
   PropertyInfo{.name = "level_exit", .type = "bool", .default_value = false},
};

static constexpr MechanismSchema door_schema{
   .type_name = "KeenDoor",
   .layer_name = "keen_doors",
   .default_width = 64,
   .default_height = 64,
   .properties = door_properties,
};

const auto registered_keen_door = []()
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(door_schema);
   registry.markAsNonVisual("keen_doors");
   registry.mapGroupToLayer("KeenDoor", "keen_doors");

   registry.registerObjectGroup(
      "KeenDoor",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = std::make_shared<KeenDoor>(parent);
         mechanism->setup(data);
         mechanisms["keen_doors"]->push_back(mechanism);
      }
   );

   return true;
}();

//! one press of the up button moves the player once, no matter how many doors he lands in
bool up_released = true;
}  // namespace

KeenDoor::KeenDoor(GameNode* parent) : GameNode(parent)
{
   setClassName(typeid(KeenDoor).name());
}

std::string_view KeenDoor::objectName() const
{
   return "KeenDoor";
}

void KeenDoor::setup(const GameDeserializeData& data)
{
   setObjectId(data._tmx_object->_name);

   _rect_px = sf::FloatRect{
      {data._tmx_object->_x_px, data._tmx_object->_y_px}, {data._tmx_object->_width_px, data._tmx_object->_height_px}
   };

   if (data._tmx_object->_properties == nullptr)
   {
      return;
   }

   const auto& property_map = data._tmx_object->_properties->_map;
   _destination_px.x = static_cast<float>(ValueReader::readValue<int32_t>("destination_x_px", property_map).value_or(0));
   _destination_px.y = static_cast<float>(ValueReader::readValue<int32_t>("destination_y_px", property_map).value_or(0));
   _level_exit = ValueReader::readValue<bool>("level_exit", property_map).value_or(false);

   addChunks(_rect_px);
}

void KeenDoor::update(const sf::Time&)
{
   const auto& player = PlayerRegistry::getFirst();
   const auto controls = player->getControls();
   if (controls == nullptr)
   {
      return;
   }

   if (!controls->isUpButtonPressed())
   {
      up_released = true;
      _armed = true;
      return;
   }

   const auto inside = sfcompat::findIntersection(player->getPixelRectFloat(), _rect_px).has_value();
   if (!inside || !_armed || !up_released)
   {
      return;
   }

   _armed = false;
   up_released = false;

   if (_level_exit)
   {
      Log::Info() << "exit door '" << getObjectId() << "' used, ending the level";
      LevelScript::getCurrent()->nextLevel();
      return;
   }

   player->setBodyViaPixelPosition(_destination_px.x, _destination_px.y);
   Log::Info() << "door '" << getObjectId() << "' used, moving player to " << _destination_px.x << ", " << _destination_px.y;
}

std::optional<sf::FloatRect> KeenDoor::getBoundingBoxPx()
{
   return _rect_px;
}
