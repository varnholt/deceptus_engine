#include "watervalve.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tools/log.h"
#include "game/io/valuereader.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"
#include "game/mechanisms/waterpool.h"

#include <algorithm>
#include <array>

namespace
{
constexpr auto default_water_valve_flow_px2_per_s = 2000.0f;

constexpr std::array water_valve_properties{
   PropertyInfo{.name = "from", .type = "string", .default_value = std::string_view{""}},
   PropertyInfo{.name = "to", .type = "string", .default_value = std::string_view{""}},
   PropertyInfo{.name = "flow_px2_per_s", .type = "float", .default_value = default_water_valve_flow_px2_per_s},
   PropertyInfo{.name = "enabled", .type = "bool", .default_value = false},
   PropertyInfo{.name = "serialized", .type = "bool", .default_value = false},
};

constexpr MechanismSchema water_valve_schema{
   .type_name = "WaterValve",
   .layer_name = "water_valves",
   .default_width = 24,
   .default_height = 24,
   .properties = water_valve_properties,
};

const auto registered_watervalve = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(water_valve_schema);
   registry.mapGroupToLayer("WaterValve", "water_valves");

   const auto create = [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
   { mechanisms["water_valves"]->push_back(std::make_shared<WaterValve>(parent, data)); };
   registry.registerLayerName("water_valves", create);
   registry.registerObjectGroup("WaterValve", create);
   return true;
}();
}  // namespace

WaterValve::WaterValve(GameNode* parent, const GameDeserializeData& data) : GameNode(parent)
{
   setClassName(typeid(WaterValve).name());
   setObjectId(data._tmx_object->_name);

   _rect_px = {{data._tmx_object->_x_px, data._tmx_object->_y_px}, {data._tmx_object->_width_px, data._tmx_object->_height_px}};
   _flow_px2_per_s = default_water_valve_flow_px2_per_s;

   auto enabled = false;
   if (data._tmx_object->_properties)
   {
      const auto& map = data._tmx_object->_properties->_map;
      _from_id = ValueReader::readValue<std::string>("from", map).value_or("");
      _to_id = ValueReader::readValue<std::string>("to", map).value_or("");
      _flow_px2_per_s = ValueReader::readValue<float>("flow_px2_per_s", map).value_or(_flow_px2_per_s);
      enabled = ValueReader::readValue<bool>("enabled", map).value_or(enabled);
      _serialized = ValueReader::readValue<bool>("serialized", map).value_or(_serialized);
   }
   setEnabled(enabled);
}

std::string_view WaterValve::objectName() const
{
   return "WaterValve";
}

void WaterValve::resolvePools(const std::vector<std::shared_ptr<GameMechanism>>& mechanisms)
{
   const auto findVolume = [this, &mechanisms](const std::string& pool_id) -> std::shared_ptr<WaterVolume>
   {
      if (pool_id.empty())
      {
         return nullptr;
      }

      for (const auto& mechanism : mechanisms)
      {
         const auto pool = std::dynamic_pointer_cast<WaterPool>(mechanism);
         if (pool && (pool->getObjectId() == pool_id))
         {
            return pool->getVolume();
         }
      }

      Log::Error() << "water valve " << getObjectId() << " refers to unknown pool " << pool_id;
      return nullptr;
   };

   _from = findVolume(_from_id);
   _to = findVolume(_to_id);

   // a mistyped pool must not turn a connection into an endless inlet or drain
   if ((!_from_id.empty() && !_from) || (!_to_id.empty() && !_to))
   {
      _from.reset();
      _to.reset();
   }
}

void WaterValve::update(const sf::Time& dt)
{
   if (!isEnabled())
   {
      return;
   }

   const auto max_amount_px2 = _flow_px2_per_s * dt.asSeconds();
   if (_from && _to)
   {
      const auto amount_px2 = computeBalancingFlowPx2(*_from, *_to, max_amount_px2);
      _from->addAmountPx2(-amount_px2);
      _to->addAmountPx2(amount_px2);
   }
   else if (_from)
   {
      _from->addAmountPx2(-max_amount_px2);
   }
   else if (_to)
   {
      _to->addAmountPx2(max_amount_px2);
   }
}

std::optional<sf::FloatRect> WaterValve::getBoundingBoxPx()
{
   return _rect_px;
}

void WaterValve::serializeState(nlohmann::json& j)
{
   if (!_serialized)
   {
      return;
   }

   if (_object_id.empty())
   {
      Log::Warning() << "a water valve has been configured to be serialized but it doesn't have any id";
      return;
   }

   j[_object_id] = {{"open", isEnabled()}};
}

void WaterValve::deserializeState(const nlohmann::json& j)
{
   // a valve that isn't saved follows its lever, an older save game must not override that
   if (!_serialized)
   {
      return;
   }

   setEnabled(j.at("open").get<bool>());
}
