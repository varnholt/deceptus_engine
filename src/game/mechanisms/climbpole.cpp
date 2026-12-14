#include "climbpole.h"

#include "game/mechanisms/gamemechanismdeserializerconstants.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"

namespace
{
static constexpr MechanismSchema pole_schema{
   .type_name = "ClimbPole",
   .layer_name = layer_name_climb_poles,
   .default_width = 32,
   .default_height = 128,
};

const auto registered_climb_pole = []()
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(pole_schema);
   registry.markAsNonVisual(std::string{layer_name_climb_poles});
   registry.mapGroupToLayer("ClimbPole", std::string{layer_name_climb_poles});

   registry.registerObjectGroup(
      "ClimbPole",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = std::make_shared<ClimbPole>(parent);
         mechanism->setup(data);
         mechanisms[std::string{layer_name_climb_poles}]->push_back(mechanism);
      }
   );

   return true;
}();
}  // namespace

ClimbPole::ClimbPole(GameNode* parent) : GameNode(parent)
{
   setClassName(typeid(ClimbPole).name());
}

std::string_view ClimbPole::objectName() const
{
   return "ClimbPole";
}

void ClimbPole::setup(const GameDeserializeData& data)
{
   setObjectId(data._tmx_object->_name);

   _rect_px = sf::FloatRect{
      {data._tmx_object->_x_px, data._tmx_object->_y_px}, {data._tmx_object->_width_px, data._tmx_object->_height_px}
   };

   addChunks(_rect_px);
}

std::optional<sf::FloatRect> ClimbPole::getBoundingBoxPx()
{
   return _rect_px;
}
