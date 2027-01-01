#include "watersurface.h"

#include <cmath>
#include <array>
#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "game/debug/debugdraw.h"
#include "game/io/texturepool.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"
#include "game/player/playerregistry.h"

#include <iostream>

namespace
{
static constexpr int32_t default_water_surface_z = 20;
static constexpr float default_water_surface_splash_factor = 1.0f;
static constexpr float default_water_surface_spread = 1.2f;
static constexpr int32_t default_water_surface_opacity = 255;
static constexpr int32_t default_water_surface_clamp_segment_count = 0;
static constexpr float default_water_surface_pixel_ratio = 0.0f;
static constexpr std::array water_surface_properties{
   PropertyInfo{.name = "z", .type = "int", .default_value = default_water_surface_z},
   PropertyInfo{.name = "splash_factor", .type = "float", .default_value = default_water_surface_splash_factor},
   PropertyInfo{.name = "spread", .type = "float", .default_value = default_water_surface_spread},
   PropertyInfo{.name = "opacity", .type = "int", .default_value = default_water_surface_opacity},
   PropertyInfo{.name = "clamp_segment_count", .type = "int", .default_value = default_water_surface_clamp_segment_count},
   PropertyInfo{.name = "pixel_ratio", .type = "float", .default_value = default_water_surface_pixel_ratio},
};
static constexpr std::array water_surface_emitter_properties{
   PropertyInfo{.name = "reference", .type = "string", .default_value = std::string_view{""}, .required = true},
   PropertyInfo{.name = "velocity", .type = "float", .default_value = 2.0f},
   PropertyInfo{.name = "interval_min_s", .type = "float", .default_value = 0.3f},
   PropertyInfo{.name = "interval_max_s", .type = "float", .default_value = 0.6f},
   PropertyInfo{.name = "count", .type = "int", .default_value = int32_t{1}},
   PropertyInfo{.name = "x_from_px", .type = "float", .default_value = 0.0f},
   PropertyInfo{.name = "x_to_px", .type = "float", .default_value = 96.0f},
   PropertyInfo{.name = "width_px", .type = "float", .default_value = 96.0f},
};
static constexpr MechanismSchema water_surface_emitter_schema{
   .type_name = "WaterSurfaceEmitter",
   .layer_name = "water_surface_emitter",
   .default_width = 96,
   .default_height = 24,
   .properties = water_surface_emitter_properties,
};
static constexpr MechanismSchema water_surface_schema{
   .type_name = "WaterSurface",
   .layer_name = "water_surface",
   .default_width = 240,
   .default_height = 24,
   .properties = water_surface_properties,
};
const auto registered_watersurface = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(water_surface_schema);
   registry.registerSchema(water_surface_emitter_schema);
   registry.mapGroupToLayer("WaterSurface", "water_surface");

   registry.registerLayerName(
      "water_surface",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = std::make_shared<WaterSurface>(parent, data);
         mechanisms["water_surface"]->push_back(mechanism);
      }
   );
   registry.registerObjectGroup(
      "WaterSurface",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = std::make_shared<WaterSurface>(parent, data);
         mechanisms["water_surface"]->push_back(mechanism);
      }
   );
   return true;
}();
}  // namespace

namespace
{

float frand(float min = 0.0f, float max = 1.0f)
{
   const auto val = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
   return min + val * (max - min);
}

std::vector<WaterSurface*> surfaces;
std::vector<WaterSurface::SplashEmitter> emitters;

}  // namespace

// #define DEBUG_WATERSURFACE 1

namespace
{
// mechanisms are culled by chunk distance to the player, which is coarse: one a couple of chunks
// away is still drawn in full even when the camera cannot see any of it. that is worth avoiding
// here because drawing this mechanism is not cheap, so the bounding box is checked against the
// view first
bool isOnScreen(const sf::View& view, const std::optional<sf::FloatRect>& bounding_box)
{
   if (!bounding_box.has_value())
   {
      return true;
   }

   const auto view_center = sfcompat::getViewCenter(view);
   const auto view_size = sfcompat::getViewSize(view);
   if (view_size.x <= 0.0f || view_size.y <= 0.0f)
   {
      return true;
   }

   const sf::FloatRect view_rect{{view_center.x - view_size.x * 0.5f, view_center.y - view_size.y * 0.5f}, {view_size.x, view_size.y}};

   return sfcompat::findIntersection(view_rect, bounding_box.value()).has_value();
}
}  // namespace

#ifdef DECEPTUS_VRSFML
void WaterSurface::draw(sf::RenderTarget& color, sf::RenderTarget& normal)
{
   draw(color, normal, {});
}

void WaterSurface::draw(sf::RenderTarget& color, sf::RenderTarget& /*normal*/, const sf::RenderStates& incoming_states)
{
   if (!isOnScreen(incoming_states.view, getVisibleRectPx()))
   {
      return;
   }

   if (_body.has_value())
   {
      drawBody(color, sf::RenderStates{.view = incoming_states.view});
      return;
   }

   //
   //         __--4
   //   __- 2-    |
   // 0-    |\    |
   // | \   | \   |
   // |  \  |  \  |
   // |   \ |   \ |
   // +-----+-----+
   // 1     3     5
   //

   // draw water gradient
   sf::RenderStates states;
   states.texture = _gradient.get();

   if (_pixel_ratio.has_value())
   {
      states.blendMode = sf::BlendMode{sf::BlendMode::Factor::One, sf::BlendMode::Factor::OneMinusSrcAlpha};
      _render_texture->clear({0, 0, 0, 0});
#ifdef DEBUG_WATERSURFACE
      _render_texture->clear({255, 0, 0, 200});
#endif
      _render_texture->draw(_vertices, states);
      _render_texture->display();

      sf::RenderStates composite_states = incoming_states;
      composite_states.blendMode = sf::BlendAlpha;
      composite_states.texture = &_render_texture->getTexture();
      color.draw(*render_texture_sprite, composite_states);
   }
   else
   {
      states.view = incoming_states.view;
      color.draw(_vertices, states);
   }

#ifdef DEBUG_WATERSURFACE
   DebugDraw::drawRect(color, _bounding_box);
#endif

#ifdef DEBUG_WATERSURFACE
   auto index = 0;
   const auto segment_width = _bounding_box.size.x / (_segments.size() - 1);
   std::vector<sf::Vertex> sf_lines;
   const auto x_offset = _bounding_box.position.x;
   const auto y_offset = _bounding_box.position.y;

   for (const auto& segment : _segments)
   {
      const auto x = x_offset + static_cast<float>(index * segment_width);
      const auto y = y_offset + segment._height;
      sf_lines.push_back(sf::Vertex{sf::Vector2f{x, y}, sf::Color::White});
      index++;
   }

   color.draw(sf_lines.data(), sf_lines.size(), sf::PrimitiveType::LineStrip);
#endif
}
#else
void WaterSurface::draw(sf::RenderTarget& color, sf::RenderTarget& /*normal*/)
{
   if (!isOnScreen(color.getView(), getVisibleRectPx()))
   {
      return;
   }

   if (_body.has_value())
   {
      drawBody(color, {});
      return;
   }

   //
   //         __--4
   //   __- 2-    |
   // 0-    |\    |
   // | \   | \   |
   // |  \  |  \  |
   // |   \ |   \ |
   // +-----+-----+
   // 1     3     5
   //

   // draw water gradient
   sf::RenderStates states;
   states.texture = _gradient.get();

   if (_pixel_ratio.has_value())
   {
      states.blendMode = sf::BlendMode{sf::BlendMode::Factor::One, sf::BlendMode::Factor::OneMinusSrcAlpha};
      _render_texture->clear({0, 0, 0, 0});
#ifdef DEBUG_WATERSURFACE
      _render_texture->clear({255, 0, 0, 200});
#endif
      _render_texture->draw(_vertices, states);
      _render_texture->display();
      states.blendMode = sf::BlendAlpha;
      color.draw(*render_texture_sprite, states);
   }
   else
   {
      color.draw(_vertices, states);
   }

#ifdef DEBUG_WATERSURFACE
   DebugDraw::drawRect(color, _bounding_box);
#endif

#ifdef DEBUG_WATERSURFACE
   auto index = 0;
   const auto segment_width = _bounding_box.size.x / (_segments.size() - 1);
   std::vector<sf::Vertex> sf_lines;
   const auto x_offset = _bounding_box.position.x;
   const auto y_offset = _bounding_box.position.y;

   for (const auto& segment : _segments)
   {
      const auto x = x_offset + static_cast<float>(index * segment_width);
      const auto y = y_offset + segment._height;
      sf_lines.push_back(sf::Vertex{sf::Vector2f{x, y}, sf::Color::White});
      index++;
   }

   color.draw(sf_lines.data(), sf_lines.size(), sf::PrimitiveType::LineStrip);
#endif
}

void WaterSurface::draw(sf::RenderTarget& color, sf::RenderTarget& normal, const sf::RenderStates& /*states*/)
{
   draw(color, normal);
}
#endif

void WaterSurface::update(const sf::Time& dt)
{
   // safeguard against me debugging this :)
   if (dt.asMilliseconds() > 16 * 2)
   {
      // std::cout << "panic. " << dt.asMilliseconds() << std::endl;
      return;
   }

   const auto elapsed_s = dt.asSeconds();
   updateEmitters(elapsed_s);

   auto player = PlayerRegistry::getFirst();

   bool splash_needed = false;
   auto splash_velocity_factor = 1.0f;

   // initialize 'player is in water' so it triggers only when the player crosses the surface
   if (!_player_was_in_water.has_value())
   {
      _player_was_in_water = player->isInWater();
   }

   if (_player_was_in_water != player->isInWater())
   {
      if (_player_was_in_water.value())
      {
         // the wave amplitude should be smaller when leaving the water
         splash_velocity_factor = 0.6f;
      }

      _player_was_in_water = player->isInWater();
      splash_needed = true;
   }

   if (splash_needed)
   {
      const auto intersection = sfcompat::findIntersection(player->getPixelRectFloat(), _bounding_box);
      if (intersection.has_value())
      {
         const auto velocity = splash_velocity_factor * player->getBody()->GetLinearVelocity().y * _config._splash_factor;
         const auto normalized_intersection =
            (intersection.value().position.x + (player->getPixelRectFloat().size.x / 2.0f) - _bounding_box.position.x) /
            _bounding_box.size.x;
         const auto index = static_cast<int32_t>(normalized_intersection * _segments.size());

         splash(index, velocity);
      }
   }

   for (auto& segment : _segments)
   {
      segment.update(_config._dampening, _config._tension);
      segment.resetDeltas();
   }

   // integrate a few times
   constexpr auto integration_steps = 8;
   for (auto j = 0; j < integration_steps; j++)
   {
      for (auto segment_index = 0; segment_index < _segments.size(); segment_index++)
      {
         if (segment_index > 0)
         {
            const auto delta_left = _config._spread * (_segments[segment_index]._height - _segments[segment_index - 1]._height) *
                                    elapsed_s * _config._animation_speed;

            _segments[segment_index]._delta_left = delta_left;
            _segments[segment_index - 1]._velocity += delta_left;
         }

         if (segment_index < _segments.size() - 1)
         {
            const auto delta_right = _config._spread * (_segments[segment_index]._height - _segments[segment_index + 1]._height) *
                                     elapsed_s * _config._animation_speed;

            _segments[segment_index]._delta_right = delta_right;
            _segments[segment_index + 1]._velocity += delta_right;
         }
      }

      // update heights based on deltas
      for (auto segment_index = 0; segment_index < _segments.size(); segment_index++)
      {
         if (segment_index > 0)
         {
            _segments[segment_index - 1]._height += _segments[segment_index]._delta_left;
         }

         if (segment_index < _segments.size() - 1)
         {
            _segments[segment_index + 1]._height += _segments[segment_index]._delta_right;
         }
      }
   }

   // only update the top parts of the poly because the bottom doesn't move
   updateVertices(0);
}

std::optional<sf::FloatRect> WaterSurface::getBoundingBoxPx()
{
   return _bounding_box;
}

void WaterSurface::Segment::update(float dampening, float tension)
{
   const auto x = _target_height - _height;
   _velocity += tension * x - _velocity * dampening;
   _height += _velocity;
}

void WaterSurface::Segment::resetDeltas()
{
   _delta_left = 0.0f;
   _delta_right = 0.0f;
}

void WaterSurface::splash(int32_t index, float velocity)
{
   const auto start_index = std::max(0, index);
   const auto stop_index = std::min<size_t>(_segments.size() - 1, index + 1);

   for (auto i = start_index; i < stop_index; i++)
   {
      _segments[index]._velocity = velocity;
   }
}

bool WaterSurface::splashAt(const sf::Vector2f& position_px, float velocity_y_m_per_s, float velocity_factor)
{
   // the crossing point lies on the surface line, which waves move up and down by up to this much
   constexpr auto surface_tolerance_px = 24.0f;

   const auto inside_x =
      (position_px.x >= _bounding_box.position.x) && (position_px.x < _bounding_box.position.x + _bounding_box.size.x);
   const auto near_surface = std::abs(position_px.y - _bounding_box.position.y) <= surface_tolerance_px;
   if (!inside_x || !near_surface || _segments.empty())
   {
      return false;
   }

   const auto normalized_x = (position_px.x - _bounding_box.position.x) / _bounding_box.size.x;
   const auto index = static_cast<int32_t>(normalized_x * _segments.size());
   splash(index, velocity_factor * velocity_y_m_per_s * _config._splash_factor);
   return true;
}

void WaterSurface::setBody(const sf::Color& color, float bottom_y_px)
{
   _body = Body{._color = color, ._bottom_y_px = bottom_y_px};

   // the waves take a lighter tone of the water colour and fade out into the water below
   const auto lighten = [](uint8_t channel) { return static_cast<uint8_t>(channel + (255 - channel) / 3); };
   _gradient.reset();
   for (std::size_t vertex_index = 0; vertex_index < _vertices.getVertexCount(); ++vertex_index)
   {
      const auto alpha = (vertex_index & 1) ? uint8_t{0} : _opacity;
      _vertices[vertex_index].color = sf::Color{lighten(color.r), lighten(color.g), lighten(color.b), alpha};
   }
}

void WaterSurface::setSurface(float surface_y_px, float height_px)
{
   _bounding_box.position.y = surface_y_px;
   _bounding_box.size.y = height_px;
   updateVertices(0);
   updateVertices(1);

   if (render_texture_sprite)
   {
      const sf::Vector2f position_px{_bounding_box.position.x, surface_y_px - height_px};
#ifdef DECEPTUS_VRSFML
      render_texture_sprite->position = position_px;
#else
      render_texture_sprite->setPosition(position_px);
#endif
   }
}

sf::FloatRect WaterSurface::getVisibleRectPx() const
{
   auto rect_px = _bounding_box;
   if (_body.has_value())
   {
      rect_px.size.y = std::max(rect_px.size.y, _body->_bottom_y_px - rect_px.position.y);
   }
   return rect_px;
}

void WaterSurface::drawBody(sf::RenderTarget& color, const sf::RenderStates& states) const
{
   // flat bands below the surface, lighter towards the top, like hand drawn water tiles
   struct Band
   {
      float _top_offset_px;
      float _lightness;
      bool _opaque;
   };
   constexpr std::array<Band, 4> bands{{{0.0f, 0.5f, true}, {2.0f, 0.24f, false}, {8.0f, 0.1f, false}, {20.0f, 0.0f, false}}};
   constexpr auto vertices_per_quad = 6;

   const auto lighten = [](uint8_t channel, float lightness)
   { return static_cast<uint8_t>(static_cast<float>(channel) + static_cast<float>(255 - channel) * lightness); };

   const auto& body_color = _body->_color;
   const auto bottom_y_px = _body->_bottom_y_px;
   const auto column_count = _segments.size() - 1;
   const auto column_width_px = _bounding_box.size.x / static_cast<float>(column_count);

   sf::VertexArray vertices(sf::PrimitiveType::Triangles, column_count * bands.size() * vertices_per_quad);
   std::size_t vertex_index = 0;
   for (std::size_t column = 0; column < column_count; column++)
   {
      const auto& segment = _segments[column];
      const auto left_px = _bounding_box.position.x + static_cast<float>(column) * column_width_px;
      const auto right_px = left_px + column_width_px;

      // whole pixels make the waves move in steps
      const auto surface_y_px = std::round(_bounding_box.position.y + segment._height * segment._clamp_scale);

      for (std::size_t band_index = 0; band_index < bands.size(); band_index++)
      {
         const auto& band = bands[band_index];
         const auto is_last_band = (band_index + 1 == bands.size());
         const auto top_px = std::min(surface_y_px + band._top_offset_px, bottom_y_px);
         const auto band_bottom_px = is_last_band ? bottom_y_px : std::min(surface_y_px + bands[band_index + 1]._top_offset_px, bottom_y_px);
         const sf::Color band_color{
            lighten(body_color.r, band._lightness),
            lighten(body_color.g, band._lightness),
            lighten(body_color.b, band._lightness),
            band._opaque ? uint8_t{255} : body_color.a
         };

         const std::array<sf::Vector2f, vertices_per_quad> corners_px{{
            {left_px, top_px},
            {right_px, top_px},
            {left_px, band_bottom_px},
            {left_px, band_bottom_px},
            {right_px, top_px},
            {right_px, band_bottom_px},
         }};
         for (const auto& corner_px : corners_px)
         {
            vertices[vertex_index].position = corner_px;
            vertices[vertex_index].color = band_color;
            vertex_index++;
         }
      }
   }

   color.draw(vertices, states);
}

void WaterSurface::addEmitter(GameNode* /*parent*/, const GameDeserializeData& data)
{
   SplashEmitter emitter;

   emitter._bounding_box.position.x = data._tmx_object->_x_px;
   emitter._bounding_box.position.y = data._tmx_object->_y_px;
   emitter._bounding_box.size.x = data._tmx_object->_width_px;
   emitter._bounding_box.size.y = data._tmx_object->_height_px;

   if (data._tmx_object->_properties)
   {
      // figure out the emitter's parent
      auto ref_it = data._tmx_object->_properties->_map.find("reference");
      if (ref_it != data._tmx_object->_properties->_map.end())
      {
         emitter._parent_reference = ref_it->second->_value_string.value();
      }

      // read emitter properties
      auto readFloatValue = [&](const std::string& key) -> std::optional<float>
      {
         auto it = data._tmx_object->_properties->_map.find(key);
         if (it != data._tmx_object->_properties->_map.end())
         {
            return it->second->_value_float.value();
         }
         return std::nullopt;
      };

      emitter._x_from_px = readFloatValue("x_from_px").value_or(0.0f);
      emitter._x_to_px = readFloatValue("x_to_px").value_or(data._tmx_object->_width_px);
      emitter._interval_min_s = readFloatValue("interval_min_s").value_or(0.3f);
      emitter._interval_max_s = readFloatValue("interval_max_s").value_or(0.6f);
      emitter._velocity = readFloatValue("velocity").value_or(2.0f);
      emitter._width_px = readFloatValue("width_px").value_or(data._tmx_object->_width_px);

      auto count_it = data._tmx_object->_properties->_map.find("count");
      if (count_it != data._tmx_object->_properties->_map.end())
      {
         emitter._count = count_it->second->_value_int.value();
      }
   }

   emitters.push_back(emitter);
}

void WaterSurface::merge()
{
   for (auto& emitter : emitters)
   {
      const auto it = std::find_if(
         surfaces.begin(), surfaces.end(), [emitter](const auto& surface) { return emitter._parent_reference == surface->getObjectId(); }
      );

      if (it != surfaces.end())
      {
         auto* surface = *it;
         emitter._x_offset_to_parent_px = emitter._bounding_box.position.x - surface->_bounding_box.position.x;
         surface->_emitters.push_back(emitter);
      }
      else
      {
         Log::Error() << "water surface emitter with reference '" << emitter._parent_reference << "' is orphaned";
      }
   }

   emitters.clear();
   surfaces.clear();
}

void WaterSurface::updateVertices(int32_t start_index)
{
   constexpr auto increment = 2;  // we either update all upper or all lower vertices
   auto index = start_index;
   auto width_index = 0;

   auto x_offset = 0.0f;
   auto y_offset = 0.0f;
   if (!_pixel_ratio.has_value())
   {
      x_offset = _bounding_box.position.x;
      y_offset = _bounding_box.position.y;
   }
   else
   {
      y_offset = _bounding_box.size.y / _pixel_ratio.value();
   }

   for (const auto& segment : _segments)
   {
      const auto x = x_offset + static_cast<float>(width_index * _segment_width);
      const auto y = (index & 1) ? (y_offset + _bounding_box.size.y) : (y_offset + segment._height * segment._clamp_scale);

      _vertices[index].position.x = x;
      _vertices[index].position.y = y;

      index += increment;
      width_index++;
   }
}

WaterSurface::WaterSurface(GameNode* /*parent*/, const GameDeserializeData& data)
{
   setClassName(typeid(WaterSurface).name());
   setObjectId(data._tmx_object->_name);

   surfaces.push_back(this);

   _bounding_box.position.x = data._tmx_object->_x_px;
   _bounding_box.position.y = data._tmx_object->_y_px;
   _bounding_box.size.x = data._tmx_object->_width_px;
   _bounding_box.size.y = data._tmx_object->_height_px;

   addChunks(_bounding_box);

   auto segment_count = static_cast<int32_t>(_bounding_box.size.x / 2);
   std::optional<int32_t> clamp_segment_count;

   std::string gradient_texture = "data/sprites/water_surface_gradient.png";

   // read properties
   if (data._tmx_object->_properties)
   {
      auto z_it = data._tmx_object->_properties->_map.find("z");
      if (z_it != data._tmx_object->_properties->_map.end())
      {
         setZ(static_cast<uint32_t>(z_it->second->_value_int.value()));
      }

      auto segment_it = data._tmx_object->_properties->_map.find("segment_count");
      if (segment_it != data._tmx_object->_properties->_map.end())
      {
         segment_count = static_cast<int32_t>(segment_it->second->_value_int.value());

         if (segment_count > _bounding_box.size.x)
         {
            Log::Error() << "segment_count " << segment_count << " exceeds bounding box width " << _bounding_box.size.x;
         }
      }

      auto pixel_ratio_it = data._tmx_object->_properties->_map.find("pixel_ratio");
      if (pixel_ratio_it != data._tmx_object->_properties->_map.end())
      {
         _pixel_ratio = pixel_ratio_it->second->_value_float.value();
         segment_count = static_cast<int32_t>(static_cast<float>(segment_count) / _pixel_ratio.value());
      }

      auto clamp_segment_count_it = data._tmx_object->_properties->_map.find("clamp_segment_count");
      if (clamp_segment_count_it != data._tmx_object->_properties->_map.end())
      {
         clamp_segment_count = static_cast<int32_t>(clamp_segment_count_it->second->_value_int.value());
      }

      auto opacity_it = data._tmx_object->_properties->_map.find("opacity");
      if (opacity_it != data._tmx_object->_properties->_map.end())
      {
         _opacity = static_cast<uint8_t>(opacity_it->second->_value_int.value());
      }

      auto tension_it = data._tmx_object->_properties->_map.find("tension");
      if (tension_it != data._tmx_object->_properties->_map.end())
      {
         _config._tension = tension_it->second->_value_float.value();
      }

      auto dampening_it = data._tmx_object->_properties->_map.find("dampening");
      if (dampening_it != data._tmx_object->_properties->_map.end())
      {
         _config._dampening = dampening_it->second->_value_float.value();
      }

      auto spread_it = data._tmx_object->_properties->_map.find("spread");
      if (spread_it != data._tmx_object->_properties->_map.end())
      {
         _config._spread = spread_it->second->_value_float.value();
      }

      auto animation_speed_it = data._tmx_object->_properties->_map.find("animation_speed");
      if (animation_speed_it != data._tmx_object->_properties->_map.end())
      {
         _config._animation_speed = animation_speed_it->second->_value_float.value();
      }

      auto splash_factor_it = data._tmx_object->_properties->_map.find("splash_factor");
      if (splash_factor_it != data._tmx_object->_properties->_map.end())
      {
         _config._splash_factor = splash_factor_it->second->_value_float.value();
      }

      auto gradient_texture_it = data._tmx_object->_properties->_map.find("gradient_texture");
      if (gradient_texture_it != data._tmx_object->_properties->_map.end())
      {
         gradient_texture = gradient_texture_it->second->_value_string.value();
      }
   }

   for (auto i = 0; i < segment_count; i++)
   {
      _segments.emplace_back();
   }

   // clamp corner edges if configured: the surface is pinned at its ends and eases into its free movement, so it
   // bends into the edge instead of meeting it in a corner
   if (clamp_segment_count.has_value())
   {
      if (clamp_segment_count.value() * 2 < _segments.size())
      {
         for (auto i = 0; i < clamp_segment_count; i++)
         {
            const auto t = static_cast<float>(i) / static_cast<float>(clamp_segment_count.value());
            const auto scale = t * t * (3.0f - 2.0f * t);
            _segments[i]._clamp_scale = scale;
            _segments[_segments.size() - 1 - i]._clamp_scale = scale;
         }
      }
      else
      {
         Log::Error() << "clamp_segment_count must be smaller than half of the segment_count";
      }
   }

   _vertices.setPrimitiveType(sf::PrimitiveType::TriangleStrip);
   _vertices.resize(segment_count * 2);

   for (std::size_t vertex_index = 0; vertex_index < _vertices.getVertexCount(); ++vertex_index)
   {
      _vertices[vertex_index].texCoords.x = (vertex_index & 1) ? 48.0f : 0.0f;
      _vertices[vertex_index].color.a = _opacity;
   }

   // segment size - 1 has been chosen here to cover the entire range of the bounding box
   _segment_width = (_bounding_box.size.x / (_segments.size() - 1)) / _pixel_ratio.value_or(1.0f);
   updateVertices(0);
   updateVertices(1);

   const auto box_width = static_cast<int32_t>(_bounding_box.size.x);
   if (box_width % segment_count != 0)
   {
      Log::Error() << "box with width " << box_width << "px cannot be divided into " << segment_count << " segments";
   }

   _gradient = TexturePool::getInstance().get(gradient_texture);

   // if a pixel ratio is configured, we gotta render to texture
   if (_pixel_ratio.has_value())
   {
      try
      {
#ifdef DECEPTUS_VRSFML
         auto created_texture = sf::RenderTexture::create(sf::Vector2u(
            static_cast<int32_t>(_bounding_box.size.x / _pixel_ratio.value()),
            static_cast<int32_t>((_bounding_box.size.y * 2.0f) / _pixel_ratio.value())
         ));
         _render_texture = std::make_unique<sf::RenderTexture>(std::move(*created_texture));
#else
         _render_texture = std::make_unique<sf::RenderTexture>(sf::Vector2u(
            static_cast<int32_t>(_bounding_box.size.x / _pixel_ratio.value()),
            static_cast<int32_t>((_bounding_box.size.y * 2.0f) / _pixel_ratio.value())
         ));
#endif
      }
      catch (...)
      {
         Log::Error() << "could not create render texture";
      }

      _render_texture->setSmooth(false);
#ifdef DECEPTUS_VRSFML
      render_texture_sprite = std::make_unique<sf::Sprite>();
      render_texture_sprite->position = {_bounding_box.position.x, _bounding_box.position.y - _bounding_box.size.y};
      render_texture_sprite->scale = {_pixel_ratio.value(), _pixel_ratio.value()};
      const auto render_texture_size = _render_texture->getTexture().getSize();
      render_texture_sprite->textureRect =
         sf::FloatRect{{0.0f, 0.0f}, {static_cast<float>(render_texture_size.x), static_cast<float>(render_texture_size.y)}};
#else
      render_texture_sprite = std::make_unique<sf::Sprite>(_render_texture->getTexture());
      render_texture_sprite->setPosition({_bounding_box.position.x, _bounding_box.position.y - _bounding_box.size.y});
      render_texture_sprite->scale({_pixel_ratio.value(), _pixel_ratio.value()});
#endif
   }
}

std::string_view WaterSurface::objectName() const
{
   return "WaterSurface";
}

void WaterSurface::updateEmitters(float elapsed_s)
{
   for (auto& emitter : _emitters)
   {
      emitter._elapsed_s += elapsed_s;

      if (emitter._elapsed_s > emitter._interval_s)
      {
         // reset emitter time
         emitter._elapsed_s = 0.0f;
         emitter._interval_s = frand(emitter._interval_min_s, emitter._interval_max_s);

         // generate splashes
         for (auto emitter_index = 0; emitter_index < emitter._count; emitter_index++)
         {
            const auto left_px = frand(emitter._x_from_px, emitter._x_to_px - emitter._width_px);
            const auto left_with_offset_px = emitter._x_offset_to_parent_px + left_px;
            const auto right_with_offset_px = emitter._x_offset_to_parent_px + left_px + emitter._width_px;

            const auto left_normalized = left_with_offset_px / _bounding_box.size.x;
            const auto right_normalized = right_with_offset_px / _bounding_box.size.x;

            const auto left_index = static_cast<int32_t>(left_normalized * _segments.size());
            const auto right_index = static_cast<int32_t>(right_normalized * _segments.size());

            for (auto index = left_index; index < right_index; index++)
            {
               splash(index, emitter._velocity);
            }
         }
      }
   }
}
