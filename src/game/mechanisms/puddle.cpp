#include "puddle.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "game/effects/waterdisturbances.h"
#include "game/io/valuereader.h"
#include "game/level/levelregistry.h"
#include "game/mechanisms/gamemechanismdeserializerconstants.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"

#include <array>
#include <ranges>

namespace
{
constexpr auto shader_path = "data/shaders/reflection_water.frag";
constexpr sf::Color water_tint{150, 170, 190};
constexpr auto default_strength = 0.75f;

// the ground can lie a little above the puddle's upper edge. what touches it there stands in the puddle all the
// same, so its ring is moved down to where the water is wide enough to show it
constexpr auto ground_reach_px = 8.0f;
constexpr auto ground_ripple_depth_px = 5.0f;

constexpr std::array puddle_properties{
   PropertyInfo{.name = "enabled", .type = "bool", .default_value = true},
   PropertyInfo{.name = "strength", .type = "float", .default_value = default_strength},
   PropertyInfo{.name = "wave_px", .type = "float", .default_value = 1.0f},
   PropertyInfo{.name = "fade_px", .type = "float", .default_value = 64.0f},
   PropertyInfo{.name = "squash", .type = "float", .default_value = 1.6f},
   PropertyInfo{.name = "ripples", .type = "float", .default_value = 1.0f},
};

constexpr MechanismSchema puddle_schema{
   .type_name = "Puddle",
   .layer_name = layer_name_reflections,
   .default_width = 96,
   .default_height = 24,
   .properties = puddle_properties,
};

const auto registered_puddle = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(puddle_schema);
   registry.registerObjectGroup(
      std::string{puddle_schema.type_name},
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      { mechanisms[std::string{layer_name_reflections}]->push_back(std::make_shared<Puddle>(parent, data)); }
   );
   return true;
}();
}  // namespace

Puddle::Puddle(GameNode* parent, const GameDeserializeData& data) : Reflection(parent, data, shader_path, water_tint, default_strength)
{
   setClassName(typeid(Puddle).name());

   if (data._tmx_object->_properties)
   {
      const auto& map = data._tmx_object->_properties->_map;
      _wave_px = ValueReader::readValue<float>("wave_px", map).value_or(_wave_px);
      _fade_px = ValueReader::readValue<float>("fade_px", map).value_or(_fade_px);
      _squash = ValueReader::readValue<float>("squash", map).value_or(_squash);
      _ripple_strength = ValueReader::readValue<float>("ripples", map).value_or(_ripple_strength);
   }
}

std::string_view Puddle::objectName() const
{
   return "Puddle";
}

void Puddle::update(const sf::Time& dt)
{
   _elapsed += dt;
   _ripples.update(dt);
   collectRipples();
}

void Puddle::collectRipples()
{
   const auto top_px = _rect.position.y;
   for (const auto& disturbance : LevelRegistry::getCurrent()->getWaterDisturbances().getCurrent())
   {
      auto position_px = disturbance._pos_px;
      if ((position_px.y < top_px) && (position_px.y > top_px - ground_reach_px))
      {
         position_px.y = top_px + ground_ripple_depth_px;
      }

      if (_rect.contains(position_px))
      {
         _ripples.add(position_px, disturbance._strength);
      }
   }
}

void Puddle::setSurfaceUniforms(sfcompat::Shader& shader, const sf::FloatRect& view_rect_px)
{
   shader.setUniform("u_time", _elapsed.asSeconds());
   shader.setUniform("u_wave_px", _wave_px);
   shader.setUniform("u_axis", (_rect.position.y - view_rect_px.position.y) / view_rect_px.size.y);
   shader.setUniform("u_squash", _squash);
   shader.setUniform("u_fade", _fade_px / view_rect_px.size.y);

   const auto ripples = _ripples.getRipples() |
                        std::views::transform(
                           [&](const auto& ripple)
                           {
                              const auto on_screen_px = ripple._pos_px - view_rect_px.position;
                              return sf::Glsl::Vec4{on_screen_px.x, on_screen_px.y, ripple._age_s, ripple._strength * _ripple_strength};
                           }
                        ) |
                        std::ranges::to<std::vector>();
   shader.setUniform("u_ripple_count", static_cast<int32_t>(ripples.size()));
   if (!ripples.empty())
   {
      shader.setUniformArray("u_ripples", ripples.data(), ripples.size());
   }
}
