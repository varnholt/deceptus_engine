#include "roomscene.h"

#include "framework/tmxparser/tmxanimation.h"
#include "framework/tmxparser/tmxframe.h"
#include "framework/tmxparser/tmximage.h"
#include "framework/tmxparser/tmximagelayer.h"
#include "framework/tmxparser/tmxlayer.h"
#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxobjectgroup.h"
#include "framework/tmxparser/tmxparser.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxtile.h"
#include "framework/tmxparser/tmxtileset.h"
#include "game/io/valuereader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <numeric>
#include <ranges>

namespace
{
constexpr auto tile_size_px = 24;
constexpr auto max_z = 50;
constexpr auto max_color_value = 255.0f;
constexpr auto milliseconds_per_second = 1000.0f;
constexpr auto top_animation_layer_name = "waterfall";
constexpr auto waterfall_noise_path = "data/effects/cloud.png";

using PropertyMap = std::map<std::string, std::shared_ptr<TmxProperty>>;

template <typename Element>
PropertyMap readProperties(const Element& element)
{
   return element._properties ? element._properties->_map : PropertyMap{};
}

std::expected<std::shared_ptr<sf::Texture>, std::string> loadTexture(const std::filesystem::path& path)
{
   auto texture = std::make_shared<sf::Texture>();
   if (!texture->loadFromFile(path))
   {
      return std::unexpected("unable to read " + path.string());
   }
   return texture;
}

sf::FloatRect visibleRect(const sf::View& view)
{
   return {view.getCenter() - (view.getSize() * 0.5f), view.getSize()};
}

/// \brief the tile an animated tile shows at the given time, or the tile itself without an animation
int32_t currentTileIndex(const TmxTileSet& tile_set, int32_t tile_index, float time_s)
{
   const auto tile = tile_set._tile_map.find(tile_index);
   if ((tile == tile_set._tile_map.end()) || !tile->second->_animation || tile->second->_animation->_frames.empty())
   {
      return tile_index;
   }

   const auto& frames = tile->second->_animation->_frames;
   const auto duration_ms =
      std::accumulate(frames.begin(), frames.end(), 0, [](auto sum, const auto& frame) { return sum + frame->_duration_ms; });
   if (duration_ms <= 0)
   {
      return frames.front()->_tile_id;
   }

   auto remaining_ms = static_cast<int32_t>(time_s * milliseconds_per_second) % duration_ms;
   for (const auto& frame : frames)
   {
      if (remaining_ms < frame->_duration_ms)
      {
         return frame->_tile_id;
      }
      remaining_ms -= frame->_duration_ms;
   }

   return frames.back()->_tile_id;
}

void appendTile(sf::VertexArray& vertices, const sf::Vector2f& position, const sf::Vector2f& texture_position, const sf::Color& color)
{
   constexpr std::array<sf::Vector2f, 6> corners{{{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}};
   for (const auto& corner : corners)
   {
      const auto offset = corner * static_cast<float>(tile_size_px);
      vertices.append(sf::Vertex{position + offset, color, texture_position + offset});
   }
}
}  // namespace

std::expected<RoomScene, std::string> RoomScene::load(const std::string& level_path)
{
   TmxParser parser;
   parser.parse(level_path);
   if (parser.getElements().empty())
   {
      return std::unexpected("unable to read level " + level_path);
   }

   RoomScene scene;
   const auto level_directory = std::filesystem::path{level_path}.parent_path().string();

   for (const auto& element : parser.getElements())
   {
      std::expected<void, std::string> added;
      switch (element->_type)
      {
         case TmxElement::Type::TypeTileSet:
         {
            added = scene.addTileSet(std::static_pointer_cast<TmxTileSet>(element));
            break;
         }
         case TmxElement::Type::TypeImageLayer:
         {
            added = scene.addImageLayer(std::static_pointer_cast<TmxImageLayer>(element), level_directory);
            break;
         }
         case TmxElement::Type::TypeLayer:
         {
            scene.addTileLayer(std::static_pointer_cast<TmxLayer>(element));
            break;
         }
         case TmxElement::Type::TypeObjectGroup:
         {
            scene.addWaterfalls(static_cast<const TmxObjectGroup&>(*element));
            break;
         }
         default:
         {
            break;
         }
      }

      if (!added.has_value())
      {
         return std::unexpected(added.error());
      }
   }

   if (scene._waterfalls.empty())
   {
      return std::unexpected("there is no waterfall in " + level_path);
   }

   const auto noise_texture = loadTexture(waterfall_noise_path);
   if (!noise_texture.has_value())
   {
      return std::unexpected(noise_texture.error());
   }
   scene._noise_texture = noise_texture.value();
   scene._noise_texture->setRepeated(true);

   scene.findPipes();
   std::ranges::sort(scene._waterfalls, {}, [](const Waterfall& waterfall) { return waterfall._rect.position.x; });
   return scene;
}

std::expected<void, std::string> RoomScene::addTileSet(const std::shared_ptr<TmxTileSet>& tile_set)
{
   // paths are relative to the file that describes the tileset, which is the level or an own tsx file
   const auto base_directory = tile_set->_source.empty() ? tile_set->_path : tile_set->_path.parent_path();
   const auto texture = loadTexture(base_directory / tile_set->_image->_source);
   if (!texture.has_value())
   {
      return std::unexpected(texture.error());
   }

   _tile_sets[tile_set->_first_gid] = {tile_set, texture.value()};
   return {};
}

std::expected<void, std::string> RoomScene::addImageLayer(const std::shared_ptr<TmxImageLayer>& layer, const std::string& level_directory)
{
   const auto properties = readProperties(*layer);
   if (ValueReader::readValue<bool>("use_parallax", properties).value_or(false))
   {
      return {};
   }

   const auto texture = loadTexture(std::filesystem::path{level_directory} / layer->_image->_source);
   if (!texture.has_value())
   {
      return std::unexpected(texture.error());
   }

   ImageLayer image_layer{._layer = layer, ._texture = texture.value()};
   image_layer._z = ValueReader::readValue<int32_t>("z", properties).value_or(0);
   _image_layers.push_back(image_layer);
   return {};
}

void RoomScene::addTileLayer(const std::shared_ptr<TmxLayer>& layer)
{
   const auto properties = readProperties(*layer);
   const auto is_parallax_layer = properties.contains("factor_x");
   const auto is_stencil_layer = properties.contains("stencil_reference");
   if (layer->_visible && !is_parallax_layer && !is_stencil_layer)
   {
      _tile_layers.push_back(layer);
   }
}

void RoomScene::addWaterfalls(const TmxObjectGroup& object_group)
{
   for (const auto& object : object_group._objects | std::views::values)
   {
      const auto properties = readProperties(*object);
      const auto fragment_shader = ValueReader::readValue<std::string>("fragment_shader", properties).value_or(std::string{});
      if (!fragment_shader.contains("waterfall"))
      {
         continue;
      }

      Waterfall waterfall;
      waterfall._id = object->_id;
      waterfall._rect = {{object->_x_px, object->_y_px}, {object->_width_px, object->_height_px}};
      waterfall._uv_width = ValueReader::readValue<float>("uv_width", properties).value_or(waterfall._uv_width);
      waterfall._uv_height = ValueReader::readValue<float>("uv_height", properties).value_or(waterfall._uv_height);
      waterfall._time_offset = ValueReader::readValue<float>("time_offset_s", properties).value_or(waterfall._time_offset);
      waterfall._z = ValueReader::readValue<int32_t>("z", properties).value_or(waterfall._z);
      _waterfalls.push_back(waterfall);
   }
}

void RoomScene::findPipes()
{
   std::ranges::for_each(_waterfalls, [](Waterfall& waterfall) { waterfall._pipe_top = waterfall._rect.position.y; });

   const auto layer = std::ranges::find(_tile_layers, top_animation_layer_name, [](const auto& tile_layer) { return tile_layer->_name; });
   if (layer == _tile_layers.end())
   {
      return;
   }

   for (auto& waterfall : _waterfalls)
   {
      const auto column = static_cast<int32_t>(waterfall._rect.position.x) / tile_size_px;
      const auto first_row = static_cast<int32_t>(waterfall._rect.position.y) / tile_size_px;
      const auto has_tile = [&](int32_t row) { return (row >= 0) && ((*layer)->_data[(row * (*layer)->_width_tl) + column] != 0); };

      auto row = first_row;
      while (has_tile(row - 1))
      {
         row--;
      }

      if (row < first_row)
      {
         waterfall._pipe_top = static_cast<float>(row * tile_size_px);
      }
   }
}

const std::vector<Waterfall>& RoomScene::waterfalls() const
{
   return _waterfalls;
}

void RoomScene::draw(sf::RenderTarget& target, WaterfallShader& shader, float time_s, bool top_animation_shown) const
{
   const auto visible_rect = visibleRect(target.getView());

   // per depth the game draws tile layers first, then its shader quads, then image layers
   for (auto z = 0; z <= max_z; z++)
   {
      for (const auto& layer : _tile_layers)
      {
         const auto is_hidden = !top_animation_shown && (layer->_name == top_animation_layer_name);
         if ((layer->_z == z) && !is_hidden)
         {
            drawTileLayer(target, *layer, time_s);
         }
      }

      for (auto waterfall : _waterfalls)
      {
         if (!top_animation_shown)
         {
            waterfall._rect.size.y += waterfall._rect.position.y - waterfall._pipe_top;
            waterfall._rect.position.y = waterfall._pipe_top;
         }

         if ((waterfall._z == z) && visible_rect.findIntersection(waterfall._rect).has_value())
         {
            shader.draw(target, waterfall, *_noise_texture, time_s);
         }
      }

      for (const auto& image_layer : _image_layers)
      {
         if (image_layer._z == z)
         {
            drawImageLayer(target, image_layer);
         }
      }
   }
}

void RoomScene::drawTileLayer(sf::RenderTarget& target, const TmxLayer& layer, float time_s) const
{
   const sf::Vector2f layer_position{static_cast<float>(layer._position_x_px), static_cast<float>(layer._position_y_px)};
   const auto visible_rect = visibleRect(target.getView());
   const auto first = (visible_rect.position - layer_position) / static_cast<float>(tile_size_px);
   const auto last = first + (visible_rect.size / static_cast<float>(tile_size_px));
   const auto first_column = std::max(0, static_cast<int32_t>(std::floor(first.x)));
   const auto first_row = std::max(0, static_cast<int32_t>(std::floor(first.y)));
   const auto last_column = std::min(static_cast<int32_t>(layer._width_tl) - 1, static_cast<int32_t>(std::floor(last.x)));
   const auto last_row = std::min(static_cast<int32_t>(layer._height_tl) - 1, static_cast<int32_t>(std::floor(last.y)));
   const sf::Color color{255, 255, 255, static_cast<uint8_t>(layer._opacity * max_color_value)};

   std::map<const sf::Texture*, sf::VertexArray> vertices_per_texture;
   for (auto row = first_row; row <= last_row; row++)
   {
      for (auto column = first_column; column <= last_column; column++)
      {
         const auto tile_id = layer._data[(row * layer._width_tl) + column];
         const auto following_tile_set = _tile_sets.upper_bound(tile_id);
         if ((tile_id <= 0) || (following_tile_set == _tile_sets.begin()))
         {
            continue;
         }

         const auto& [tile_set, texture] = std::prev(following_tile_set)->second;
         const auto tile_index = currentTileIndex(*tile_set, tile_id - tile_set->_first_gid, time_s);
         const sf::Vector2f texture_position{
            static_cast<float>((tile_index % tile_set->_columns) * tile_size_px),
            static_cast<float>((tile_index / tile_set->_columns) * tile_size_px)
         };
         const sf::Vector2f tile_position{static_cast<float>(column * tile_size_px), static_cast<float>(row * tile_size_px)};

         auto& vertices = vertices_per_texture.try_emplace(texture.get(), sf::PrimitiveType::Triangles).first->second;
         appendTile(vertices, layer_position + tile_position, texture_position, color);
      }
   }

   for (const auto& [texture, vertices] : vertices_per_texture)
   {
      target.draw(vertices, texture);
   }
}

void RoomScene::drawImageLayer(sf::RenderTarget& target, const ImageLayer& image_layer) const
{
   sf::Sprite sprite{*image_layer._texture};
   sprite.setPosition({image_layer._layer->_offset_x_px, image_layer._layer->_offset_y_px});
   sprite.setColor(sf::Color{255, 255, 255, static_cast<uint8_t>(image_layer._layer->_opacity * max_color_value)});
   target.draw(sprite);
}
