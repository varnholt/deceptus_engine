#include "reflection.h"

#include "framework/math/triangulation.h"
#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxpolygon.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "game/io/valuereader.h"
#include "game/rendering/reflectionpicture.h"

#include <algorithm>
#include <ranges>

namespace
{
std::vector<sf::Vector2f> readOutline(const TmxObject& object)
{
   std::vector<sf::Vector2f> outline{
      {0.0f, 0.0f}, {object._width_px, 0.0f}, {object._width_px, object._height_px}, {0.0f, object._height_px}
   };

   if (object._polygon)
   {
      outline = object._polygon->_polyline;
   }

   for (auto& point : outline)
   {
      point += sf::Vector2f{object._x_px, object._y_px};
   }

   return outline;
}

sf::FloatRect findBounds(const std::vector<sf::Vector2f>& points)
{
   const auto [left, right] = std::ranges::minmax(points | std::views::transform(&sf::Vector2f::x));
   const auto [top, bottom] = std::ranges::minmax(points | std::views::transform(&sf::Vector2f::y));
   return {{left, top}, {right - left, bottom - top}};
}

sf::FloatRect toRect(const sf::View& view)
{
   const auto size = sfcompat::getViewSize(view);
   return {sfcompat::getViewCenter(view) - (size * 0.5f), size};
}
}  // namespace

Reflection::Reflection(
   GameNode* parent,
   const GameDeserializeData& data,
   const std::string& shader_path,
   const sf::Color& tint,
   float default_strength
)
    : GameNode(parent), _picture(ReflectionPicture::getShared()), _color(tint)
{
   // the overlay pass comes after the lighting and hands over the finished picture
   _is_overlay = true;

   const auto& object = *data._tmx_object;
   setObjectId(object._name);

   auto strength = default_strength;
   if (object._properties)
   {
      const auto& map = object._properties->_map;
      setEnabled(ValueReader::readValue<bool>("enabled", map).value_or(true));
      strength = ValueReader::readValue<float>("strength", map).value_or(strength);
   }
   _color.a = static_cast<uint8_t>(255.0f * std::clamp(strength, 0.0f, 1.0f));

   auto outline = readOutline(object);
   _rect = findBounds(outline);
   _triangles_px = Triangulation::triangulate(std::move(outline));
   addChunks(_rect);

   if (!_shader.loadFromFragment(shader_path))
   {
      Log::Error() << "could not load " << shader_path;
   }
}

void Reflection::updateSpritePositions()
{
   _picture->startFrame();
}

void Reflection::draw(sf::RenderTarget& target, sf::RenderTarget& /*normal*/, const sf::RenderStates& level_states)
{
#ifdef DECEPTUS_VRSFML
   const auto view = level_states.view;
#else
   const auto view = target.getView();
#endif

   const auto view_rect_px = toRect(view);
   const auto on_screen = sfcompat::findIntersection(view_rect_px, _rect).has_value();
   if (!isEnabled() || !_shader.isLoaded() || !on_screen)
   {
      return;
   }

   const auto captured = _picture->capture(target, view);
   if (!captured.has_value())
   {
      Log::Error() << captured.error();
      return;
   }

   // the texture coordinates are the place on the screen; where to look from there is up to the shader
   const auto target_size = target.getSize();
   const sf::Vector2f scale{
      static_cast<float>(target_size.x) / view_rect_px.size.x, static_cast<float>(target_size.y) / view_rect_px.size.y
   };
   const auto vertices = _triangles_px |
                         std::views::transform(
                            [&](const auto& point)
                            {
                               const auto on_screen_px = point - view_rect_px.position;
                               return sf::Vertex{point, _color, {on_screen_px.x * scale.x, on_screen_px.y * scale.y}};
                            }
                         ) |
                         std::ranges::to<std::vector>();

   _shader.setUniform("u_texture", _picture->getPicture());
   _shader.setUniform("u_characters", _picture->getCharacters());
   _shader.setUniform("u_view_size_px", view_rect_px.size);
   setSurfaceUniforms(_shader, view_rect_px);

   auto states = level_states;
   states.texture = &_picture->getPicture();
   states.shader = &_shader.native();
#ifdef DECEPTUS_VRSFML
   target.draw(vertices, sf::PrimitiveType::Triangles, states);
#else
   target.draw(vertices.data(), vertices.size(), sf::PrimitiveType::Triangles, states);
#endif
}

std::optional<sf::FloatRect> Reflection::getBoundingBoxPx()
{
   return _rect;
}
