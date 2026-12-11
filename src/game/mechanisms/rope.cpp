#include "rope.h"

#include "framework/math/sfmlmath.h"
#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxpolyline.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tools/sfmlcompat.h"
#include "game/io/texturepool.h"
#include "game/io/valuereader.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"
#include "game/player/playerregistry.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <ranges>

int32_t Rope::_instance_counter = 0;

namespace
{
//!< rope 1 is the plain rope with a single knot, rope 2 the vine rope with its hook and side knots.
//!< the rect width is also the rope's width on screen, so the knots keep sticking out of the strand.
//!< not constexpr: the wasm compat shim wraps IntRect to keep the implicit widening to FloatRect
//!< that VRSFML's textureRect needs, and its constructors are not constexpr the way vanilla's are
const std::array rope_texture_rects{
   sf::IntRect{{0, 0}, {7, 141}},
   sf::IntRect{{12, 0}, {11, 120}},
};

static constexpr std::array rope_properties{
   PropertyInfo{.name = "z", .type = "int", .default_value = int32_t{20}},
   PropertyInfo{.name = "texture", .type = "string", .default_value = default_rope_texture},
   PropertyInfo{.name = "sprite", .type = "int", .default_value = int32_t{1}},
   PropertyInfo{.name = "damping", .type = "float", .default_value = 0.0f},
   PropertyInfo{.name = "pin", .type = "int", .default_value = int32_t{0}},
};
static constexpr MechanismSchema rope_schema{
   .type_name = "Rope",
   .layer_name = "ropes",
   .default_width = 24,
   .default_height = 96,
   .properties = rope_properties,
};
const auto registered_rope = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(rope_schema);

   registry.mapGroupToLayer("Rope", "ropes");

   registry.registerLayerName(
      "ropes",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = std::make_shared<Rope>(parent);
         mechanism->setup(data);
         mechanisms["ropes"]->push_back(mechanism);
      }
   );
   registry.registerObjectGroup(
      "Rope",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = std::make_shared<Rope>(parent);
         mechanism->setup(data);
         mechanisms["ropes"]->push_back(mechanism);
      }
   );
   return true;
}();
}  // namespace

Rope::Rope(GameNode* parent) : GameNode(parent)
{
   setClassName(typeid(Rope).name());

   setZ(16);

   // chain element setup
   _rope_element_shape.SetAsBox(0.0125f, 0.0125f);
   _rope_element_fixture_def.shape = &_rope_element_shape;
   _rope_element_fixture_def.density = 20.0f;
   _rope_element_fixture_def.friction = 0.2f;

   _instance_counter++;
   _push_time_s = static_cast<float>(_instance_counter);
}

std::string_view Rope::objectName() const
{
   return "Rope";
}

void Rope::draw(sf::RenderTarget& color, sf::RenderTarget& normal)
{
   draw(color, normal, {});
}

void Rope::updateSpritePositions()
{
   if (_chain_elements.size() < 2)
   {
      return;
   }

   _strip = buildStrip(readDrawnChainPoints());
}

std::vector<Rope::DrawnPoint> Rope::readDrawnChainPoints() const
{
   // the chain positions this frame is drawn at, between the last two simulation steps. They are
   // interpolated in meters and converted to pixels when the vertex is built, so the rounding to
   // whole pixels happens once, on the vertex itself
   const auto alpha = RenderInterpolation::getAlpha();
   const auto interpolated = [this, alpha](std::size_t index)
   {
      if (index >= _chain_positions_current_m.size())
      {
         return _chain_elements[index]->GetPosition();
      }

      const auto& current_m = _chain_positions_current_m[index];
      if (index >= _chain_positions_previous_m.size())
      {
         return current_m;
      }

      const auto& previous_m = _chain_positions_previous_m[index];
      return b2Vec2{previous_m.x + (current_m.x - previous_m.x) * alpha, previous_m.y + (current_m.y - previous_m.y) * alpha};
   };

   std::vector<DrawnPoint> points;

   // the part of the image above the pin is tied above the anchor and does not move
   if (_pin_row_px > 0)
   {
      const auto rows_above_anchor_in_elements = static_cast<float>(_pin_row_px) / readImageRowsPerElement();
      const auto anchor_m = b2Vec2{static_cast<float>(_position_px.x * MPP), static_cast<float>(_position_px.y * MPP)};
      points.push_back({anchor_m - b2Vec2{0.0f, rows_above_anchor_in_elements * _segment_length_m}, -rows_above_anchor_in_elements});
   }

   for (auto i = 0u; i < _chain_elements.size(); i++)
   {
      points.push_back({interpolated(i), static_cast<float>(i)});
   }

   return points;
}

float Rope::readImageRowsPerElement() const
{
   return static_cast<float>(_texture_rect_px.size.y - _pin_row_px) / static_cast<float>(_segment_count);
}

std::vector<sf::Vertex> Rope::buildStrip(const std::vector<DrawnPoint>& points) const
{
   const auto rows_per_element = readImageRowsPerElement();

   std::optional<b2Vec2> q1_prev;
   std::optional<b2Vec2> q4_prev;

   std::vector<sf::Vertex> strip;

   for (auto i = 0u; i + 1 < points.size(); i++)
   {
      const auto c1_pos_m = points[i]._position_m;
      const auto c2_pos_m = points[i + 1]._position_m;

      const auto thickness_m = static_cast<float>(_texture_rect_px.size.x) * MPP * 0.5f;

      const auto dist = (c2_pos_m - c1_pos_m);
      if (dist.LengthSquared() < b2_epsilon)
      {
         continue;
      }

      auto normal_vec = b2Vec2(dist.y, -dist.x);
      normal_vec.Normalize();

      const auto q1 = q1_prev.value_or(c1_pos_m - (thickness_m * normal_vec));
      const auto q2 = c2_pos_m - (thickness_m * normal_vec);
      const auto q3 = c2_pos_m + (thickness_m * normal_vec);
      const auto q4 = q4_prev.value_or(c1_pos_m + (thickness_m * normal_vec));

      q1_prev = q2;
      q4_prev = q3;

      const auto row_0_px = static_cast<float>(_pin_row_px) + points[i]._element_position * rows_per_element;
      const auto row_1_px = static_cast<float>(_pin_row_px) + points[i + 1]._element_position * rows_per_element;

      const auto v1 = sf::Vertex(
         sf::Vector2f(q1.x * PPM, q1.y * PPM),
         sf::Color::White,
         sf::Vector2f(static_cast<float>(_texture_rect_px.position.x), static_cast<float>(_texture_rect_px.position.y + row_0_px))
      );
      const auto v2 = sf::Vertex(
         sf::Vector2f(q2.x * PPM, q2.y * PPM),
         sf::Color::White,
         sf::Vector2f(static_cast<float>(_texture_rect_px.position.x), static_cast<float>(_texture_rect_px.position.y + row_1_px))
      );
      const auto v3 = sf::Vertex(
         sf::Vector2f(q3.x * PPM, q3.y * PPM),
         sf::Color::White,
         sf::Vector2f(
            static_cast<float>(_texture_rect_px.position.x + _texture_rect_px.size.x),
            static_cast<float>(_texture_rect_px.position.y + row_1_px)
         )
      );
      const auto v4 = sf::Vertex(
         sf::Vector2f(q4.x * PPM, q4.y * PPM),
         sf::Color::White,
         sf::Vector2f(
            static_cast<float>(_texture_rect_px.position.x + _texture_rect_px.size.x),
            static_cast<float>(_texture_rect_px.position.y + row_0_px)
         )
      );

      strip.push_back(v1);
      strip.push_back(v2);
      strip.push_back(v4);
      strip.push_back(v3);
   }

   return strip;
}

void Rope::draw(sf::RenderTarget& color, sf::RenderTarget& normal, const sf::RenderStates& incoming_states)
{
   drawStrip(color, normal, incoming_states, _strip);
}

void Rope::drawStrip(
   sf::RenderTarget& color,
   sf::RenderTarget& normal,
   const sf::RenderStates& incoming_states,
   const std::vector<sf::Vertex>& strip
)
{
   if (strip.empty())
   {
      return;
   }

   // render color texture
   sf::RenderStates states = incoming_states;
   states.texture = _texture.get();
#ifdef DECEPTUS_VRSFML
   color.draw(std::span<const sf::Vertex>{strip.data(), strip.size()}, sf::PrimitiveType::TriangleStrip, states);
#else
   color.draw(strip.data(), strip.size(), sf::PrimitiveType::TriangleStrip, states);
#endif

   // render normal map (same geometry, different texture)
   states.texture = _normal_map.get();
#ifdef DECEPTUS_VRSFML
   normal.draw(std::span<const sf::Vertex>{strip.data(), strip.size()}, sf::PrimitiveType::TriangleStrip, states);
#else
   normal.draw(strip.data(), strip.size(), sf::PrimitiveType::TriangleStrip, states);
#endif
}

void Rope::pushChain(float impulse)
{
   // each piece is pushed through its own centre; a push through any other point also spins the piece,
   // and since the joints hold the next piece a whole segment away, that spin folds the rope into a zigzag
   for (auto* element : _chain_elements)
   {
      element->ApplyLinearImpulseToCenter(b2Vec2{impulse, 0.0f}, true);
   }
}

void Rope::update(const sf::Time& dt)
{
   // mechanisms update after the world has stepped, so the pair is kept by shifting rather than by
   // reading the bodies at two different times
   _chain_positions_previous_m = _chain_positions_current_m;
   _chain_positions_current_m.clear();
   for (auto* element : _chain_elements)
   {
      _chain_positions_current_m.push_back(element->GetPosition());
   }

   // prevent glitches
   // it might make sense to come up with a more high level concept for this
   if (dt.asMilliseconds() > 500)
   {
      return;
   }

   if (!_wind_enabled)
   {
      return;
   }

   if (_player_impulse.has_value() &&
       sfcompat::findIntersection(PlayerRegistry::getFirst()->getPixelRectFloat(), _bounding_box).has_value())
   {
      // using a fix timestep for now, everything else lets box2d go nuts
      const auto impulse = PlayerRegistry::getFirst()->getBody()->GetLinearVelocity().x * _player_impulse.value() * dt.asSeconds();
      pushChain(impulse);

      // cap speed
      for (auto* body : _chain_bodies)
      {
         const auto& linear_velocity = body->GetLinearVelocity();
         body->SetLinearVelocity({std::clamp(linear_velocity.x, -3.0f, 3.0f), linear_velocity.y});
      }
   }

   // slightly push the rope all the way while it's moving from the right to the left
   _push_time_s += dt.asSeconds();
   if (_push_time_s > _push_interval_s)
   {
      const auto impulse = -_push_strength * dt.asSeconds();
      pushChain(impulse);
   }

   if (_push_time_s > _push_interval_s + _push_duration_s)
   {
      _push_time_s = 0.0f;
   }
}

std::optional<sf::FloatRect> Rope::getBoundingBoxPx()
{
   return _bounding_box;
}

#if defined(DEVELOPMENT_MODE) && !defined(DECEPTUS_VRSFML)
std::optional<sf::FloatRect> Rope::get_editor_bounds()
{
   if (_strip.empty())
   {
      return std::nullopt;
   }
   const auto [left, right] = std::ranges::minmax(_strip | std::views::transform([](const auto& vertex) { return vertex.position.x; }));
   const auto [top, bottom] = std::ranges::minmax(_strip | std::views::transform([](const auto& vertex) { return vertex.position.y; }));
   return sf::FloatRect{{left, top}, {right - left, bottom - top}};
}
#endif

void Rope::setup(const GameDeserializeData& data)
{
   const auto& property_map = data._tmx_object->_properties->_map;

   const auto texture_path = ValueReader::readValue<std::string>("texture", property_map).value_or(std::string{default_rope_texture});
   _texture = TexturePool::getInstance().get(texture_path);

   // load default flat normal map
   _normal_map = TexturePool::getInstance().get("data/sprites/default_normal.png");

   const auto rope_sprite_index = std::clamp(
      ValueReader::readValue<int32_t>("sprite", property_map).value_or(1) - 1, 0, static_cast<int32_t>(rope_texture_rects.size()) - 1
   );
   _texture_rect_px = rope_texture_rects[rope_sprite_index];
   _pin_row_px = std::clamp(ValueReader::readValue<int32_t>("pin", property_map).value_or(_pin_row_px), 0, _texture_rect_px.size.y - 1);

   // read properties
   const auto push_interval_it = data._tmx_object->_properties->_map.find("push_interval_s");
   if (push_interval_it != data._tmx_object->_properties->_map.end())
   {
      _push_interval_s = push_interval_it->second->_value_float.value();
   }

   const auto push_duration_it = data._tmx_object->_properties->_map.find("push_duration_s");
   if (push_duration_it != data._tmx_object->_properties->_map.end())
   {
      _push_duration_s = push_duration_it->second->_value_float.value();
   }

   const auto push_strength_it = data._tmx_object->_properties->_map.find("push_strength");
   if (push_strength_it != data._tmx_object->_properties->_map.end())
   {
      _push_strength = push_strength_it->second->_value_float.value();
   }

   const auto segment_it = data._tmx_object->_properties->_map.find("segments");
   if (segment_it != data._tmx_object->_properties->_map.end())
   {
      _segment_count = segment_it->second->_value_int.value();
   }

   const auto player_impulse_it = data._tmx_object->_properties->_map.find("player_impulse");
   if (player_impulse_it != data._tmx_object->_properties->_map.end())
   {
      _player_impulse = player_impulse_it->second->_value_float.value();
   }

   // init segment length
   std::vector<sf::Vector2f> path_px = data._tmx_object->_polyline->_path;
   const auto path_0_px = path_px.at(0);
   const auto path_1_px = path_px.at(1);
   const auto rope_length_px = path_1_px - path_0_px;
   _segment_length_m = (SfmlMath::length(rope_length_px) * MPP) / static_cast<float>(_segment_count);

   // init start position
   setPixelPosition(sf::Vector2i{
      static_cast<int32_t>(data._tmx_object->_x_px - data._tmx_object->_width_px),
      static_cast<int32_t>(data._tmx_object->_y_px + path_1_px.y)  // the 2nd y coord of the polyline contains the line length
   });

   //      p0
   //   +---+---+
   //   |   |   |
   //   |   |   |
   //   |   |   |
   //   |   |   |
   //   |   |   |
   //   +---+---+
   //      p1
   _bounding_box = sf::FloatRect{{data._tmx_object->_x_px - 10, data._tmx_object->_y_px}, {20, std::fabs(rope_length_px.y)}};

   addChunks(_bounding_box);

   // pin the rope to the starting point (anchor)
   const auto pos_m = b2Vec2{static_cast<float>(_position_px.x * MPP), static_cast<float>(_position_px.y * MPP)};
   _anchor_a_body = data._world->CreateBody(&_anchor_a_def);
   _anchor_a_shape.SetTwoSided(b2Vec2(pos_m.x - 0.1f, pos_m.y), b2Vec2(pos_m.x + 0.1f, pos_m.y));
   auto* anchor_fixture = _anchor_a_body->CreateFixture(&_anchor_a_shape, 0.0f);
   anchor_fixture->SetSensor(true);

   auto* previous_body = _anchor_a_body;

   for (auto i = 0; i < _segment_count; ++i)
   {
      // create chain element
      b2BodyDef chain_body_def;
      chain_body_def.type = b2_dynamicBody;
      chain_body_def.position.Set(pos_m.x, pos_m.y + chain_element_pivot_offset_m + i * _segment_length_m);
      auto* chain_body = data._world->CreateBody(&chain_body_def);
      auto* chain_fixture = chain_body->CreateFixture(&_rope_element_fixture_def);
      chain_fixture->SetSensor(true);
      _chain_bodies.push_back(chain_body);

      // attach chain element to the previous one
      const b2Vec2 anchor(pos_m.x, pos_m.y + i * _segment_length_m);
      _joint_def.Initialize(previous_body, chain_body, anchor);
      _joint_def.collideConnected = false;
      data._world->CreateJoint(&_joint_def);

      // store chain elements
      previous_body = chain_body;
      _chain_elements.push_back(chain_body);
   }

   // how quickly the rope calms down once nothing pushes it any more
   _damping = ValueReader::readValue<float>("damping", property_map).value_or(_damping);
   for (auto* chain_element : _chain_elements)
   {
      chain_element->SetLinearDamping(_damping);
      chain_element->SetAngularDamping(_damping);
   }
}

sf::Vector2i Rope::getPixelPosition() const
{
   return _position_px;
}

void Rope::setPixelPosition(const sf::Vector2i& position_px)
{
   _position_px = position_px;
}

b2Body* Rope::getAnchorBody() const
{
   return _anchor_a_body;
}
