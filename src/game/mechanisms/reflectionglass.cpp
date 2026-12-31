#include "reflectionglass.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "game/io/valuereader.h"
#include "game/mechanisms/gamemechanismdeserializerconstants.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"

#include <array>

namespace
{
constexpr auto shader_path = "data/shaders/reflection_glass.frag";

constexpr ReflectionGlass::Look mirror_look{._tint = {215, 225, 240}, ._strength = 0.6f, ._offset_px = {16.0f, -5.0f}, ._sheen = 0.12f};
constexpr ReflectionGlass::Look pane_look{._tint = {150, 170, 190}, ._strength = 0.4f, ._offset_px = {9.0f, -3.0f}, ._sheen = 0.16f};

constexpr const ReflectionGlass::Look& lookOf(ReflectionGlass::Kind kind)
{
   return (kind == ReflectionGlass::Kind::Mirror) ? mirror_look : pane_look;
}

constexpr auto makeProperties(const ReflectionGlass::Look& look)
{
   return std::array{
      PropertyInfo{.name = "enabled", .type = "bool", .default_value = true},
      PropertyInfo{.name = "strength", .type = "float", .default_value = look._strength},
      PropertyInfo{.name = "offset_x_px", .type = "float", .default_value = look._offset_px.x},
      PropertyInfo{.name = "offset_y_px", .type = "float", .default_value = look._offset_px.y},
      PropertyInfo{.name = "sheen", .type = "float", .default_value = look._sheen},
   };
}

constexpr auto mirror_properties = makeProperties(mirror_look);
constexpr auto pane_properties = makeProperties(pane_look);

constexpr MechanismSchema mirror_schema{
   .type_name = "ReflectionMirror",
   .layer_name = layer_name_reflections,
   .default_width = 72,
   .default_height = 96,
   .properties = mirror_properties,
};

constexpr MechanismSchema pane_schema{
   .type_name = "ReflectionGlassPane",
   .layer_name = layer_name_reflections,
   .default_width = 72,
   .default_height = 96,
   .properties = pane_properties,
};

void registerKind(const MechanismSchema& schema, ReflectionGlass::Kind kind)
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(schema);
   registry.registerObjectGroup(
      std::string{schema.type_name},
      [kind](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      { mechanisms[std::string{layer_name_reflections}]->push_back(std::make_shared<ReflectionGlass>(parent, data, kind)); }
   );
}

const auto registered_glass_surfaces = []
{
   registerKind(mirror_schema, ReflectionGlass::Kind::Mirror);
   registerKind(pane_schema, ReflectionGlass::Kind::Pane);
   return true;
}();
}  // namespace

ReflectionGlass::ReflectionGlass(GameNode* parent, const GameDeserializeData& data, Kind kind)
    : Reflection(parent, data, shader_path, lookOf(kind)._tint, lookOf(kind)._strength),
      _kind(kind),
      _offset_px(lookOf(kind)._offset_px),
      _sheen(lookOf(kind)._sheen)
{
   setClassName(typeid(ReflectionGlass).name());

   if (data._tmx_object->_properties)
   {
      const auto& map = data._tmx_object->_properties->_map;
      _offset_px.x = ValueReader::readValue<float>("offset_x_px", map).value_or(_offset_px.x);
      _offset_px.y = ValueReader::readValue<float>("offset_y_px", map).value_or(_offset_px.y);
      _sheen = ValueReader::readValue<float>("sheen", map).value_or(_sheen);
   }
}

std::string_view ReflectionGlass::objectName() const
{
   return (_kind == Kind::Mirror) ? mirror_schema.type_name : pane_schema.type_name;
}

void ReflectionGlass::setSurfaceUniforms(sfcompat::Shader& shader, const sf::FloatRect& view_rect_px)
{
   shader.setUniform("u_offset", sf::Vector2f{_offset_px.x / view_rect_px.size.x, _offset_px.y / view_rect_px.size.y});
   shader.setUniform("u_mirror", (_kind == Kind::Mirror) ? 1.0f : 0.0f);
   shader.setUniform("u_sheen", _sheen);
}
