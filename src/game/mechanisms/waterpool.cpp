#include "waterpool.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tmxparser/tmxtools.h"
#include "framework/tools/sfmlcompat.h"
#include "game/io/valuereader.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"
#include "game/player/playerregistry.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
constexpr auto default_water_pool_z = 20;
constexpr auto default_water_pool_speed_px_per_s = 24.0f;
constexpr std::string_view default_water_pool_color{"#9020504a"};
constexpr int32_t default_water_pool_damage_interval_ms = 500;

// height of the strip that carries the waves
constexpr auto wave_strip_height_px = 48.0f;

constexpr std::array water_pool_properties{
   PropertyInfo{.name = "z", .type = "int", .default_value = default_water_pool_z},
   PropertyInfo{.name = "depth_px", .type = "float", .default_value = 0.0f},
   PropertyInfo{.name = "color", .type = "color", .default_value = default_water_pool_color},
   PropertyInfo{.name = "damage", .type = "int", .default_value = int32_t{0}},
   PropertyInfo{.name = "damage_interval_ms", .type = "int", .default_value = default_water_pool_damage_interval_ms},
   PropertyInfo{.name = "speed_px_per_s", .type = "float", .default_value = default_water_pool_speed_px_per_s},
};

constexpr MechanismSchema water_pool_schema{
   .type_name = "WaterPool",
   .layer_name = "water_pools",
   .default_width = 240,
   .default_height = 96,
   .properties = water_pool_properties,
};

const auto registered_waterpool = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(water_pool_schema);
   registry.mapGroupToLayer("WaterPool", "water_pools");

   const auto create = [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
   {
      auto surface = std::make_shared<WaterSurface>(parent, data);
      mechanisms["water_surface"]->push_back(surface);
      mechanisms["water_pools"]->push_back(std::make_shared<WaterPool>(parent, data, surface));
   };
   registry.registerLayerName("water_pools", create);
   registry.registerObjectGroup("WaterPool", create);
   return true;
}();
}  // namespace

WaterPool::WaterPool(GameNode* parent, const GameDeserializeData& data, const std::shared_ptr<WaterSurface>& surface)
    : GameNode(parent), _surface(surface)
{
   setClassName(typeid(WaterPool).name());
   setObjectId(data._tmx_object->_name);

   const sf::FloatRect basin_px{
      {data._tmx_object->_x_px, data._tmx_object->_y_px}, {data._tmx_object->_width_px, data._tmx_object->_height_px}
   };

   auto depth_px = 0.0f;
   auto color = std::string{default_water_pool_color};
   _damage_interval = std::chrono::milliseconds(default_water_pool_damage_interval_ms);
   _speed_px_per_s = default_water_pool_speed_px_per_s;
   if (data._tmx_object->_properties)
   {
      const auto& map = data._tmx_object->_properties->_map;
      depth_px = ValueReader::readValue<float>("depth_px", map).value_or(depth_px);
      _speed_px_per_s = ValueReader::readValue<float>("speed_px_per_s", map).value_or(_speed_px_per_s);
      color = ValueReader::readValue<std::string>("color", map).value_or(color);
      _damage = ValueReader::readValue<int32_t>("damage", map).value_or(0);
      _damage_interval = std::chrono::milliseconds(
         ValueReader::readValue<int32_t>("damage_interval_ms", map).value_or(default_water_pool_damage_interval_ms)
      );
   }

   _volume = std::make_shared<WaterVolume>(basin_px, depth_px);
   const auto [red, green, blue, alpha] = TmxTools::color(color);
   _surface->setBody(sf::Color{red, green, blue, alpha}, basin_px.position.y + basin_px.size.y);
   updateSurface();
}

std::string_view WaterPool::objectName() const
{
   return "WaterPool";
}

void WaterPool::update(const sf::Time& dt)
{
   if (_target_depth_px.has_value())
   {
      const auto step_px = _speed_px_per_s * dt.asSeconds();
      const auto difference_px = _target_depth_px.value() - _volume->getDepthPx();
      _volume->setDepthPx(_volume->getDepthPx() + std::clamp(difference_px, -step_px, step_px));

      if (std::abs(difference_px) <= step_px)
      {
         _target_depth_px.reset();
      }
   }

   updateSurface();
   updateDamage(dt);
}

void WaterPool::updateDamage(const sf::Time& dt)
{
   if (_damage <= 0)
   {
      return;
   }

   const auto player = PlayerRegistry::getFirst();
   const auto player_rect_px = player->getPixelRectFloat();
   const auto is_in_pool = player->isInWater() && sfcompat::findIntersection(player_rect_px, _volume->getWaterRectPx()).has_value();
   if (!is_in_pool)
   {
      _time_until_damage = {};
      return;
   }

   _time_until_damage -= std::chrono::milliseconds(dt.asMilliseconds());
   if (_time_until_damage <= std::chrono::milliseconds{0})
   {
      player->damage(_damage);
      _time_until_damage = _damage_interval;
   }
}

std::optional<sf::FloatRect> WaterPool::getBoundingBoxPx()
{
   return _volume->getBasinPx();
}

void WaterPool::serializeState(nlohmann::json& j)
{
   if (_object_id.empty())
   {
      return;
   }

   j[_object_id] = {{"depth_px", _volume->getDepthPx()}};
   if (_target_depth_px.has_value())
   {
      j[_object_id]["target_depth_px"] = _target_depth_px.value();
   }
}

void WaterPool::deserializeState(const nlohmann::json& j)
{
   _volume->setDepthPx(j.at("depth_px").get<float>());
   _target_depth_px.reset();
   const auto target_depth_it = j.find("target_depth_px");
   if (target_depth_it != j.end())
   {
      _target_depth_px = target_depth_it->get<float>();
   }
   updateSurface();
}

std::optional<GameMechanismObserver::LuaVariant> WaterPool::getProperty(const std::string& property_name) const
{
   if (property_name == "depth_px")
   {
      return _volume->getDepthPx();
   }
   return std::nullopt;
}

const std::shared_ptr<WaterVolume>& WaterPool::getVolume() const
{
   return _volume;
}

void WaterPool::setTargetDepthPx(float depth_px)
{
   _target_depth_px = std::clamp(depth_px, 0.0f, _volume->getBasinPx().size.y);
}

void WaterPool::updateSurface()
{
   _surface->setSurface(_volume->getSurfaceYPx(), std::min(_volume->getDepthPx(), wave_strip_height_px));
   _surface->setVisible(_volume->getDepthPx() > 0.0f);
}
