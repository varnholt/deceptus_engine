#include "reflection.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxpolygon.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "game/animation/animation.h"
#include "game/io/valuereader.h"
#include "game/level/gamemechanismregistry.h"
#include "game/level/levelregistry.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"
#include "game/mechanisms/weather.h"
#include "game/player/playeranimation.h"
#include "game/player/playerregistry.h"

#include <array>
#include <cmath>
#include <memory>
#include <ranges>

namespace
{
constexpr auto layer_name = "reflections";
constexpr auto object_group_name = "Reflection";
constexpr auto shader_path = "data/shaders/reflection.frag";

constexpr auto max_ripple_count = 48;     // same as in the shader
constexpr auto ripple_duration_s = 0.7f;  // same as in the shader
constexpr auto step_distance_px = 16.0f;

constexpr std::array reflection_properties{
   PropertyInfo{.name = "surface", .type = "string", .default_value = std::string_view{"ground"}},
   PropertyInfo{.name = "strength", .type = "float", .default_value = 0.5f},
   PropertyInfo{.name = "wave_px", .type = "float", .default_value = 1.0f},
   PropertyInfo{.name = "fade_px", .type = "float", .default_value = 64.0f},
   PropertyInfo{.name = "squash", .type = "float", .default_value = 1.0f},
   PropertyInfo{.name = "offset_x_px", .type = "float", .default_value = 0.0f},
   PropertyInfo{.name = "offset_y_px", .type = "float", .default_value = 0.0f},
   PropertyInfo{.name = "ripples", .type = "float", .default_value = 1.0f},
   PropertyInfo{.name = "sheen", .type = "float", .default_value = 0.0f},
};
constexpr MechanismSchema reflection_schema{
   .type_name = object_group_name,
   .layer_name = layer_name,
   .default_width = 96,
   .default_height = 24,
   .properties = reflection_properties,
};

const auto registered_reflection = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   const auto deserialize = [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
   {
      auto mechanism = std::make_shared<Reflection>(parent);
      mechanism->setup(data);
      mechanisms[layer_name]->push_back(mechanism);
   };

   registry.registerSchema(reflection_schema);
   registry.mapGroupToLayer(object_group_name, layer_name);
   registry.registerLayerName(layer_name, deserialize);
   registry.registerObjectGroup(object_group_name, deserialize);
   return true;
}();

float cross(const sf::Vector2f& origin, const sf::Vector2f& a, const sf::Vector2f& b)
{
   return ((a.x - origin.x) * (b.y - origin.y)) - ((a.y - origin.y) * (b.x - origin.x));
}

/// \brief cuts an outline without holes or crossings into triangles by clipping one ear after another
std::vector<sf::Vector2f> triangulate(std::vector<sf::Vector2f> outline)
{
   auto area = 0.0f;
   for (auto index = 0u; index < outline.size(); index++)
   {
      area += cross({}, outline[index], outline[(index + 1) % outline.size()]);
   }
   if (area < 0.0f)
   {
      std::ranges::reverse(outline);
   }

   std::vector<sf::Vector2f> triangles;
   while (outline.size() >= 3)
   {
      const auto count = outline.size();
      const auto is_ear = [&outline, count](std::size_t index)
      {
         const auto& previous = outline[(index + count - 1) % count];
         const auto& current = outline[index];
         const auto& next = outline[(index + 1) % count];
         if (cross(previous, current, next) <= 0.0f)
         {
            return false;
         }
         return std::ranges::none_of(
            outline,
            [&](const auto& point)
            {
               const auto is_corner = (point == previous) || (point == current) || (point == next);
               return !is_corner && (cross(previous, current, point) >= 0.0f) && (cross(current, next, point) >= 0.0f) &&
                      (cross(next, previous, point) >= 0.0f);
            }
         );
      };

      const auto indices = std::views::iota(std::size_t{0}, count);
      const auto ear = std::ranges::find_if(indices, is_ear);
      const auto index = (ear != indices.end()) ? *ear : std::size_t{0};
      triangles.insert(triangles.end(), {outline[(index + count - 1) % count], outline[index], outline[(index + 1) % count]});
      outline.erase(outline.begin() + static_cast<std::ptrdiff_t>(index));
   }
   return triangles;
}

/// \brief the textures all surfaces read from, kept between frames
struct ReflectionSources
{
   sf::Texture _picture;                               //!< the picture drawn so far, which cannot be read while it is drawn to
   std::unique_ptr<sf::RenderTexture> _player_target;  //!< the player alone
   sf::Texture _player;

   void refresh(sf::RenderTexture& target)
   {
      const auto size = target.getSize();
      if (!_player_target || (_player_target->getSize() != size))
      {
         _player_target = std::make_unique<sf::RenderTexture>(size);
         _picture = sf::Texture(size);
         _player = sf::Texture(size);
      }

      target.display();
      _picture.update(target.getTexture());

      _player_target->clear(sf::Color::Transparent);
      _player_target->setView(target.getView());
      const auto& animation = PlayerRegistry::getFirst()->getPlayerAnimation();
      for (const auto& cycle : {animation->getCurrentCycle(), animation->getAuxiliaryCycle()})
      {
         if (cycle)
         {
            // the silhouette behind the foreground leaves the sprite almost transparent
            cycle->setColor(sf::Color::White);
            cycle->draw(*_player_target);
         }
      }
      _player_target->display();
      _player.update(_player_target->getTexture());
   }
};
}  // namespace

Reflection::Reflection(GameNode* parent) : GameNode(parent)
{
   setClassName(typeid(Reflection).name());

   // overlays are drawn after the lighting, which is when the picture to reflect is finished
   _is_overlay = true;
}

std::string_view Reflection::objectName() const
{
   return "Reflection";
}

void Reflection::setup(const GameDeserializeData& data)
{
   const auto& object = *data._tmx_object;
   const sf::Vector2f position{object._x_px, object._y_px};
   setObjectId(object._name);

   std::vector<sf::Vector2f> outline{
      {0.0f, 0.0f}, {object._width_px, 0.0f}, {object._width_px, object._height_px}, {0.0f, object._height_px}
   };
   if (object._polygon)
   {
      outline = object._polygon->_polyline;
   }
   for (auto& point : outline)
   {
      point += position;
   }

   const auto [left, right] = std::ranges::minmax(outline | std::views::transform(&sf::Vector2f::x));
   const auto [top, bottom] = std::ranges::minmax(outline | std::views::transform(&sf::Vector2f::y));
   _rect = {{left, top}, {right - left, bottom - top}};
   _triangles_px = triangulate(std::move(outline));
   addChunks(_rect);

   if (object._properties)
   {
      const auto& map = object._properties->_map;
      const auto surface = ValueReader::readValue<std::string>("surface", map).value_or("ground");
      _surface = (surface == "behind") ? Surface::Behind : (surface == "front") ? Surface::Front : Surface::Ground;
      if (_surface == Surface::Behind)
      {
         _color = {215, 225, 240};
      }
      _color.a = static_cast<uint8_t>(255.0f * ValueReader::readValue<float>("strength", map).value_or(0.5f));
      _wave_px = ValueReader::readValue<float>("wave_px", map).value_or(_wave_px);
      _fade_px = ValueReader::readValue<float>("fade_px", map).value_or(_fade_px);
      _squash = ValueReader::readValue<float>("squash", map).value_or(_squash);
      _offset_px.x = ValueReader::readValue<float>("offset_x_px", map).value_or(_offset_px.x);
      _offset_px.y = ValueReader::readValue<float>("offset_y_px", map).value_or(_offset_px.y);
      _ripple_strength = ValueReader::readValue<float>("ripples", map).value_or(_ripple_strength);
      _sheen = ValueReader::readValue<float>("sheen", map).value_or(_sheen);
   }

   if (!_shader.loadFromFragment(shader_path))
   {
      Log::Error() << "could not load " << shader_path;
   }
}

void Reflection::draw(sf::RenderTarget& target, sf::RenderTarget& /*normal*/)
{
   auto* picture_target = dynamic_cast<sf::RenderTexture*>(&target);
   const auto view = target.getView();
   const auto view_top_left = view.getCenter() - (view.getSize() * 0.5f);
   if ((picture_target == nullptr) || !sfcompat::findIntersection(sf::FloatRect{view_top_left, view.getSize()}, _rect).has_value())
   {
      return;
   }

   static ReflectionSources sources;
   sources.refresh(*picture_target);

   const sf::Vector2f target_size{target.getSize()};
   const auto scale = target_size.componentWiseDiv(view.getSize());
   const auto axis_px = _rect.position.y;

   sf::VertexArray vertices(sf::PrimitiveType::Triangles);
   for (const auto& point : _triangles_px)
   {
      const auto mirrored = (_surface == Surface::Ground) ? sf::Vector2f{point.x, axis_px - ((point.y - axis_px) * _squash)} : point;
      vertices.append({point, _color, (mirrored - _offset_px - view_top_left).componentWiseMul(scale)});
   }

   _shader.setUniform("u_texture", sf::Shader::CurrentTexture);
   _shader.setUniform("u_player", sources._player);
   _shader.setUniform("u_pixel", scale.componentWiseDiv(target_size));
   _shader.setUniform("u_target_size_px", target_size);
   _shader.setUniform("u_time", _elapsed.asSeconds());
   _shader.setUniform("u_wave_px", _wave_px);
   _shader.setUniform("u_axis", (axis_px - view_top_left.y) / view.getSize().y);
   _shader.setUniform("u_fade", (_surface == Surface::Ground) ? _fade_px / view.getSize().y : 0.0f);
   _shader.setUniform("u_player_only", (_surface == Surface::Behind) ? 1.0f : 0.0f);
   _shader.setUniform("u_in_front", (_surface == Surface::Front) ? 1.0f : 0.0f);
   _shader.setUniform("u_sheen", _sheen);

   const auto ripples = collectRipples() |
                        std::views::transform(
                           [&](const auto& ripple)
                           {
                              const auto position = ripple._pos_px - view_top_left;
                              return sf::Glsl::Vec4{position.x, position.y, ripple._age_s, ripple._strength * _ripple_strength};
                           }
                        ) |
                        std::ranges::to<std::vector>();
   _shader.setUniform("u_ripple_count", static_cast<int32_t>(ripples.size()));
   if (!ripples.empty())
   {
      _shader.setUniformArray("u_ripples", ripples.data(), ripples.size());
   }

   sf::RenderStates states;
   states.texture = &sources._picture;
   states.shader = &_shader.native();
   target.draw(vertices, states);
}

void Reflection::update(const sf::Time& dt)
{
   _elapsed += dt;

   if (_surface == Surface::Ground)
   {
      updateSteps(dt);
   }

   if (!_weather.has_value())
   {
      const auto mechanisms = LevelRegistry::getCurrent()->getMechanismRegistry().searchMechanismsIf(
         [](const auto& mechanism, auto) { return std::dynamic_pointer_cast<Weather>(mechanism) != nullptr; }
      );
      _weather = mechanisms |
                 std::views::transform([](const auto& mechanism)
                                       { return std::weak_ptr<Weather>{std::dynamic_pointer_cast<Weather>(mechanism)}; }) |
                 std::ranges::to<std::vector>();
   }
}

void Reflection::updateSteps(const sf::Time& dt)
{
   for (auto& step : _steps)
   {
      step._age_s += dt.asSeconds();
   }
   std::erase_if(_steps, [](const auto& step) { return step._age_s > ripple_duration_s; });

   const auto player = PlayerRegistry::getFirst();
   const auto& player_rect = player->getPixelRectFloat();
   const sf::Vector2f feet_px{player_rect.position.x + (player_rect.size.x * 0.5f), player_rect.position.y + player_rect.size.y};
   constexpr auto reach_px = 8.0f;
   const auto stands_in_it = player->isOnGround() && (feet_px.x > _rect.position.x) && (feet_px.x < _rect.position.x + _rect.size.x) &&
                             (std::abs(feet_px.y - _rect.position.y) < reach_px);
   if (!stands_in_it)
   {
      _last_step_x_px.reset();
      return;
   }

   // coming down into the water makes a bigger ring than walking through it
   const auto lands = !_last_step_x_px.has_value();
   if (lands || (std::abs(feet_px.x - _last_step_x_px.value()) > step_distance_px))
   {
      constexpr auto depth_px = 5.0f;
      _steps.push_back({{feet_px.x, _rect.position.y + depth_px}, 0.0f, lands ? 2.0f : 1.4f});
      _last_step_x_px = feet_px.x;
   }
}

std::vector<Reflection::Ripple> Reflection::collectRipples() const
{
   auto ripples = _steps;
   if ((_surface != Surface::Ground) || !_weather.has_value())
   {
      return ripples;
   }

   for (const auto& weather : _weather.value() | std::views::transform(&std::weak_ptr<Weather>::lock))
   {
      if (!weather)
      {
         continue;
      }
      for (const auto& landing : weather->getRainLandings())
      {
         if ((landing._age_s < ripple_duration_s) && _rect.contains(landing._pos_px))
         {
            ripples.push_back({landing._pos_px, landing._age_s, 1.0f});
         }
      }
   }

   // the newest ones are the strongest, so these are kept
   std::ranges::sort(ripples, {}, &Ripple::_age_s);
   ripples.resize(std::min(ripples.size(), static_cast<std::size_t>(max_ripple_count)));
   return ripples;
}

std::optional<sf::FloatRect> Reflection::getBoundingBoxPx()
{
   return _rect;
}
