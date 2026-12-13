#include "tilemap.h"

#include <ranges>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>

// tmx
#include "framework/tmxparser/tmxanimation.h"
#include "framework/tmxparser/tmxframe.h"
#include "framework/tmxparser/tmximage.h"
#include "framework/tmxparser/tmxlayer.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tmxparser/tmxtile.h"
#include "framework/tmxparser/tmxtileset.h"
#include "framework/tmxparser/tmxtools.h"
#include "framework/tools/assetsource.h"
#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "game/debug/drawcallcounter.h"
#include "game/io/texturepool.h"
#include "game/level/blendmodedeserializer.h"

namespace
{
constexpr auto tile_count_per_block = 16;
constexpr std::array quad_triangles{0, 1, 2, 0, 2, 3};

//! slack added around the view before the block window is derived from it, in pixels. the view used
//! for culling is the very one being rendered, so this only has to absorb rounding rather than any
//! camera movement, and is deliberately far smaller than the block size
constexpr auto block_margin_px = 48.0f;

void setTextureCoordinates(
   std::array<sf::Vertex, 4>& quad,
   sf::Vector2u atlas_origin,
   sf::Vector2u tile_size,
   int32_t gid,
   sf::Vector2f inset
)
{
   const auto left = static_cast<float>(atlas_origin.x) + inset.x;
   const auto top = static_cast<float>(atlas_origin.y) + inset.y;
   const auto right = static_cast<float>(atlas_origin.x + tile_size.x) - inset.x;
   const auto bottom = static_cast<float>(atlas_origin.y + tile_size.y) - inset.y;
   constexpr std::array corners{sf::Vector2f{0.0f, 0.0f}, sf::Vector2f{1.0f, 0.0f}, sf::Vector2f{1.0f, 1.0f}, sf::Vector2f{0.0f, 1.0f}};

   for (const auto& source : corners)
   {
      const auto [x, y] = TmxTools::transformTilePoint(gid, source.x, source.y);
      const auto destination = static_cast<size_t>(y ? 3.0f - x : x);
      quad[destination].texCoords = {source.x ? right : left, source.y ? bottom : top};
   }
}

}  // namespace

TileMap::~TileMap() = default;

bool TileMap::isVisible() const
{
   return _visible;
}

void TileMap::setVisible(bool visible)
{
   _visible = visible;
}

sf::Vector2u TileMap::atlasTileOrigin(uint32_t local_id) const
{
   return {
      _atlas_margin_px + (local_id % _atlas_columns) * _atlas_stride_px.x,
      _atlas_margin_px + (local_id / _atlas_columns) * _atlas_stride_px.y
   };
}

size_t TileMap::tileAnimationIndex(const std::shared_ptr<TmxAnimation>& animation)
{
   const auto known = _tile_animation_indices.find(animation.get());
   if (known != _tile_animation_indices.end())
   {
      return known->second;
   }

   TileAnimation tile_animation;
   for (const auto& frame : animation->_frames)
   {
      tile_animation._frame_origins_px.push_back(atlasTileOrigin(frame->_tile_id));
      tile_animation._duration_ms += static_cast<float>(frame->_duration_ms);
      tile_animation._frame_ends_ms.push_back(tile_animation._duration_ms);
   }

   _tile_animations.push_back(std::move(tile_animation));
   _tile_animation_indices[animation.get()] = _tile_animations.size() - 1;
   return _tile_animations.size() - 1;
}

sf::Vector2i TileMap::blockForPosition(sf::Vector2f position_px) const
{
   const auto block_width_px = static_cast<float>(_tile_size_px.x * tile_count_per_block) * _parallax_scale;
   const auto block_height_px = static_cast<float>(_tile_size_px.y * tile_count_per_block) * _parallax_scale;
   return {
      static_cast<int32_t>(std::floor(position_px.x / block_width_px)),
      static_cast<int32_t>(std::floor(position_px.y / block_height_px)),
   };
}

void TileMap::storeAnimation(const std::array<sf::Vertex, 4>& quad, int32_t gid, const std::shared_ptr<TmxAnimation>& animation)
{
   const auto block = blockForPosition(quad.front().position);
   _animated_blocks[block.y][block.x].push_back({tileAnimationIndex(animation), gid, quad});
}

void TileMap::storeStaticVertices(const std::array<sf::Vertex, 4>& quad)
{
   const auto block = blockForPosition(quad.front().position);
   auto& vertices = _vertices_static_blocks[block.y][block.x];
   vertices.setPrimitiveType(sf::PrimitiveType::Triangles);
   for (const auto corner : quad_triangles)
   {
      vertices.append(quad[corner]);
   }
}

bool TileMap::load(
   const std::shared_ptr<TmxLayer>& layer,
   const std::shared_ptr<TmxTileSet>& tileset,
   const std::filesystem::path& base_path
)
{
   if (!tileset || !tileset->_image)
   {
      return false;
   }

   _layer_name = layer->_name;
   _tileset_name = tileset->_name;

   const auto path = tileset->getImagePath(base_path);

   _texture_map = TexturePool::getInstance().get(path);
   if (!_texture_map || tileset->_tile_width_px <= 0 || tileset->_tile_height_px <= 0 || tileset->_margin_px < 0 ||
       tileset->_spacing_px < 0 || tileset->_columns < 0)
   {
      Log::Error() << "Invalid atlas for TMX layer '" << _layer_name << "': " << path;
      _visible = false;
      return false;
   }

   const auto texture_size = _texture_map->getSize();
   const auto margin = static_cast<int64_t>(tileset->_margin_px);
   const auto spacing = static_cast<int64_t>(tileset->_spacing_px);
   const auto stride_x = tileset->_tile_width_px + spacing;
   const auto stride_y = tileset->_tile_height_px + spacing;
   const auto columns = (texture_size.x - 2 * margin + spacing) / stride_x;
   const auto rows = (texture_size.y - 2 * margin + spacing) / stride_y;
   if (columns <= 0 || rows <= 0 || tileset->_columns > columns)
   {
      Log::Error() << "TMX tile grid does not fit the atlas for layer '" << _layer_name << "': " << path;
      _visible = false;
      return false;
   }
   _atlas_margin_px = static_cast<uint32_t>(margin);
   _atlas_stride_px = {static_cast<uint32_t>(stride_x), static_cast<uint32_t>(stride_y)};
   _atlas_columns = static_cast<uint32_t>(tileset->_columns > 0 ? tileset->_columns : columns);
   const auto tile_count = std::min<int64_t>(tileset->_tile_count, _atlas_columns * rows);

   // check if we have a bumpmap and, if so, load it
   const auto normal_map_filename = (path.stem().string() + "_normals" + path.extension().string());
   const auto normal_map_path = (path.parent_path() / normal_map_filename);
   if (AssetSource::exists(normal_map_path))
   {
      // Log::Info() << "found normal map for " << path.string();
      _normal_map = TexturePool::getInstance().get(normal_map_path);
   }

   _layer_position_px = {layer->_position_x_px, layer->_position_y_px};
   _parallax_scale = 1.0f;
   if (layer->_properties)
   {
      const auto& map = layer->_properties->_map;

      const auto it_parallax_value = map.find("parallax");
      if (it_parallax_value != map.end())
      {
         const auto parallax_scale = it_parallax_value->second->_value_float.value_or(1.0f);
         if (std::isfinite(parallax_scale) && parallax_scale > 0.0f)
         {
            _parallax_scale = parallax_scale;
         }
      }

      _blend_mode = BlendModeDeserializer::readBlendMode(map);

      const auto post_lighting_it = map.find("post_lighting");
      if (post_lighting_it != map.end())
      {
         _post_lighting = post_lighting_it->second->_value_bool.value();
      }
   }

   // Log::Info() << "TileMap::load: loading tileset: " << tileSet->mName << " with: texture " << path;

   _tile_size_px = sf::Vector2u(tileset->_tile_width_px, tileset->_tile_height_px);
   _visible = layer->_visible;
   _z_index = layer->_z;

   auto& tile_map = tileset->_tile_map;

   // populate the vertex array, with one quad per tile
   for (auto pos_x = 0u; pos_x < layer->_width_tl; ++pos_x)
   {
      for (auto pos_y = 0u; pos_y < layer->_height_tl; ++pos_y)
      {
         // get the current tile number
         const auto gid = layer->_data[pos_x + pos_y * layer->_width_tl];
         const auto tile_number = TmxTools::tileId(gid);

         const auto local_id = tile_number - tileset->_first_gid;
         if (tile_number == 0 || local_id < 0 || local_id >= tile_count)
         {
            continue;
         }

         const auto tx = static_cast<int32_t>(pos_x) + layer->_offset_x_px;
         const auto ty = static_cast<int32_t>(pos_y) + layer->_offset_y_px;
         const auto tile_x_px = tx * static_cast<int32_t>(_tile_size_px.x) + layer->_position_x_px;
         const auto tile_y_px = ty * static_cast<int32_t>(_tile_size_px.y) + layer->_position_y_px;

         constexpr auto size = 1;

         // shrink UV range a TINY bit to avoid fetching data from undefined texture space
         const auto tile_eps_x = 0.5f * (1.0f / static_cast<float>(_tile_size_px.x));
         const auto tile_eps_y = 0.5f * (1.0f / static_cast<float>(_tile_size_px.y));

         // define its 4 corners
         // clang-format off
         std::array<sf::Vertex, 4> quad;
         quad[0].position = sf::Vector2f(static_cast<float>(tile_x_px), static_cast<float>(tile_y_px));
         quad[1].position = sf::Vector2f(static_cast<float>(tile_x_px + static_cast<int32_t>(_tile_size_px.x) * size), static_cast<float>(tile_y_px));
         quad[2].position = sf::Vector2f(static_cast<float>(tile_x_px + static_cast<int32_t>(_tile_size_px.x) * size), static_cast<float>(tile_y_px + static_cast<int32_t>(_tile_size_px.y) * size));
         quad[3].position = sf::Vector2f(static_cast<float>(tile_x_px), static_cast<float>(tile_y_px + static_cast<int32_t>(_tile_size_px.y) * size));
         
         setTextureCoordinates(quad, atlasTileOrigin(local_id), _tile_size_px, gid, {tile_eps_x, tile_eps_y});

         const auto alpha = std::clamp(static_cast<int32_t>(layer->_opacity * 255.0f), 0, 255);
         quad[0].color = sf::Color(255, 255, 255, alpha);
         quad[1].color = sf::Color(255, 255, 255, alpha);
         quad[2].color = sf::Color(255, 255, 255, alpha);
         quad[3].color = sf::Color(255, 255, 255, alpha);
         // clang-format on

         auto it = tile_map.find(local_id);
         if (it != tile_map.end() && it->second->_animation && !it->second->_animation->_frames.empty() &&
             std::ranges::all_of(
                it->second->_animation->_frames,
                [tile_count](const auto& frame) { return frame->_tile_id >= 0 && frame->_tile_id < tile_count; }
             ))
         {
            storeAnimation(quad, gid, it->second->_animation);
         }
         else
         {
            storeStaticVertices(quad);
         }
      }
   }

   return true;
}

void TileMap::update(const sf::Time& dt)
{
   for (auto& animation : _tile_animations)
   {
      if (animation._duration_ms <= 0.0f)
      {
         continue;
      }

      animation._elapsed_ms = std::fmod(animation._elapsed_ms + dt.asSeconds() * 1000.0f, animation._duration_ms);

      // the current frame is the first one that has not ended yet
      const auto frame_end = std::ranges::upper_bound(animation._frame_ends_ms, animation._elapsed_ms);
      animation._current_frame =
         std::min(static_cast<size_t>(std::distance(animation._frame_ends_ms.begin(), frame_end)), animation._frame_ends_ms.size() - 1);
   }
}

void TileMap::appendAnimatedTile(const AnimatedTile& tile, std::vector<sf::Vertex>& vertices) const
{
   if (!tile._visible)
   {
      return;
   }

   const auto& animation = _tile_animations[tile._animation_index];
   auto quad = tile._vertices;
   setTextureCoordinates(quad, animation._frame_origins_px[animation._current_frame], _tile_size_px, tile._gid, {});
   for (const auto corner : quad_triangles)
   {
      vertices.push_back(quad[corner]);
   }
}

void TileMap::drawVertices(sf::RenderTarget& target, sf::RenderStates states, const std::vector<sf::FloatRect>& clip_rects_px) const
{
   states.transform *= getTransform();

#ifdef DEVELOPMENT_MODE
   if (DrawCallCounter::tilemap_last_target != &target)
   {
      DrawCallCounter::tilemap_target_switches++;
      DrawCallCounter::tilemap_last_target = &target;
   }
#endif

   // the block window follows the view that is actually being rendered rather than the player's
   // position. the two are not the same thing: the camera eases along behind the player, the
   // panorama pushes it further still, and a parallax layer is drawn through a view of its own that
   // sits at level_view * factor. culling around the player had to be padded until it covered all of
   // that, which is how a 640 x 360 view came to draw a 2304 x 1536 px window of tiles.
#ifdef DECEPTUS_VRSFML
   const auto& view = states.view;
#else
   const auto& view = target.getView();
#endif
   const auto view_center = sfcompat::getViewCenter(view);
   const auto view_size = sfcompat::getViewSize(view);

#ifdef DEVELOPMENT_MODE
   // the scissor is what a clipped pass actually pays for. the fill counter works in view space, so
   // without folding it in here a pass clipped to a light sprite reports the same overdraw as the
   // full screen pass it replaced - which is exactly what made the occluder clipping saving
   // invisible on the desktop instrument
   const auto clip_rect_px = DrawCallCounter::getClipRectPx(view);
   // and the target is what decides how many fragments a view pixel becomes: the same art drawn
   // into a half size normal target costs a quarter of the fill it costs in the colour target
   const auto target_fill_scale = DrawCallCounter::getTargetFillScale(target);
   const auto clip_left_px = clip_rect_px.position.x;
   const auto clip_top_px = clip_rect_px.position.y;
   const auto clip_right_px = clip_left_px + clip_rect_px.size.x;
   const auto clip_bottom_px = clip_top_px + clip_rect_px.size.y;
#endif

   // blocks are binned by the tileset's own tile size at load time, so the window has to be measured
   // in those units too - PIXELS_PER_TILE only happens to match for tilesets that use 24 px tiles
   // a tile map that never had a tileset assigned reports a zero tile size, and dividing by that
   // yields infinities that turn into meaningless block bounds
   if (_tile_size_px.x == 0 || _tile_size_px.y == 0)
   {
      return;
   }

   _batched_vertices.clear();

   const auto block_width_px = static_cast<float>(_tile_size_px.x * tile_count_per_block);
   const auto block_height_px = static_cast<float>(_tile_size_px.y * tile_count_per_block);

   const auto view_left_px = view_center.x - view_size.x * 0.5f - block_margin_px;
   const auto view_top_px = view_center.y - view_size.y * 0.5f - block_margin_px;
   const auto view_right_px = view_center.x + view_size.x * 0.5f + block_margin_px;
   const auto view_bottom_px = view_center.y + view_size.y * 0.5f + block_margin_px;

   const auto first_block_x = static_cast<int32_t>(std::floor(view_left_px / block_width_px));
   const auto last_block_x = static_cast<int32_t>(std::floor(view_right_px / block_width_px));
   const auto first_block_y = static_cast<int32_t>(std::floor(view_top_px / block_height_px));
   const auto last_block_y = static_cast<int32_t>(std::floor(view_bottom_px / block_height_px));

   // walking the blocks that exist inside the range, rather than probing every index in it, keeps
   // the work proportional to what is on screen instead of to the size of the range. that also makes
   // the loop immune to a nonsensical range: a degenerate view or tile size can produce bounds
   // spanning the whole int32 domain, and probing those index by index takes billions of lookups,
   // which is indistinguishable from a hang
   const auto row_end = _vertices_static_blocks.upper_bound(last_block_y);
   for (auto row_it = _vertices_static_blocks.lower_bound(first_block_y); row_it != row_end; ++row_it)
   {
      auto& row = row_it->second;
      const auto column_end = row.upper_bound(last_block_x);
      for (auto column_it = row.lower_bound(first_block_x); column_it != column_end; ++column_it)
      {
         const auto& block_vertices = column_it->second;
         const auto block_vertex_count = block_vertices.getVertexCount();

         // a block the caller cannot use is dropped before it is copied into the batch, so it costs
         // neither the copy nor the fill. the normal pass uses this: a block no light reaches
         // produces normals the deferred shader multiplies by a zero mask
         if (!clip_rects_px.empty())
         {
            const auto block_rect_px = sf::FloatRect{
               {static_cast<float>(column_it->first) * block_width_px, static_cast<float>(row_it->first) * block_height_px},
               {block_width_px, block_height_px}
            };

            const auto touches_clip_rect = std::ranges::any_of(
               clip_rects_px,
               [&block_rect_px](const auto& clip_rect_px)
               {
                  return block_rect_px.position.x < clip_rect_px.position.x + clip_rect_px.size.x &&
                         clip_rect_px.position.x < block_rect_px.position.x + block_rect_px.size.x &&
                         block_rect_px.position.y < clip_rect_px.position.y + clip_rect_px.size.y &&
                         clip_rect_px.position.y < block_rect_px.position.y + block_rect_px.size.y;
               }
            );

            if (!touches_clip_rect)
            {
               continue;
            }
         }

         if (block_vertex_count > 0)
         {
            _batched_vertices.insert(_batched_vertices.end(), &block_vertices[0], &block_vertices[0] + block_vertex_count);
         }
#ifdef DEVELOPMENT_MODE
         // blocks are drawn whole but only partly on screen, so scale the block's tile area by how
         // much of the block the view actually covers. counting the whole block would report fill
         // that the rasteriser never pays for
         const auto block_left_px = static_cast<float>(column_it->first) * block_width_px;
         const auto block_top_px = static_cast<float>(row_it->first) * block_height_px;
         const auto visible_width_px = std::max(
            0.0f,
            std::min(block_left_px + block_width_px, view_center.x + view_size.x * 0.5f) -
               std::max(block_left_px, view_center.x - view_size.x * 0.5f)
         );
         const auto visible_height_px = std::max(
            0.0f,
            std::min(block_top_px + block_height_px, view_center.y + view_size.y * 0.5f) -
               std::max(block_top_px, view_center.y - view_size.y * 0.5f)
         );
         const auto visible_fraction = (visible_width_px * visible_height_px) / (block_width_px * block_height_px);

         // the fraction the rasteriser is charged for, i.e. the block clipped to the scissor rather
         // than to the whole view. it stays separate from visible_fraction on purpose: that one is
         // the self check on the cull bounds and has to keep summing to view area over block area,
         // whatever a pass happens to be clipped to
         const auto rasterised_width_px =
            std::max(0.0f, std::min(block_left_px + block_width_px, clip_right_px) - std::max(block_left_px, clip_left_px));
         const auto rasterised_height_px =
            std::max(0.0f, std::min(block_top_px + block_height_px, clip_bottom_px) - std::max(block_top_px, clip_top_px));
         const auto rasterised_fraction = (rasterised_width_px * rasterised_height_px) / (block_width_px * block_height_px);

         // tiles are stored as two triangles, so six vertices make one tile - not four. dividing by
         // four overstated every count by 1.5x
         const auto tile_count = static_cast<float>(block_vertex_count / 6);
         DrawCallCounter::tilemap_pixels_submitted += static_cast<int64_t>(
            static_cast<double>(tile_count * rasterised_fraction * static_cast<float>(_tile_size_px.x * _tile_size_px.y)) *
            target_fill_scale
         );
         DrawCallCounter::tilemap_tiles_submitted += static_cast<int64_t>(tile_count * rasterised_fraction);
         DrawCallCounter::tilemap_blocks_drawn++;
         DrawCallCounter::tilemap_visible_fraction_sum += visible_fraction;
#endif
      }
   }

   // animated tiles share the static tiles' view bounds and draw after the static blocks.
#ifdef DEVELOPMENT_MODE
   const auto animated_start = _batched_vertices.size();
#endif
   const auto animated_end = _animated_blocks.upper_bound(last_block_y);
   for (auto row_it = _animated_blocks.lower_bound(first_block_y); row_it != animated_end; ++row_it)
   {
      const auto& row = row_it->second;
      const auto column_end = row.upper_bound(last_block_x);
      for (auto column_it = row.lower_bound(first_block_x); column_it != column_end; ++column_it)
      {
         for (const auto& tile : column_it->second)
         {
            appendAnimatedTile(tile, _batched_vertices);
         }
      }
   }

   if (_batched_vertices.empty())
   {
      return;
   }

#ifdef DECEPTUS_VRSFML
   target.draw(std::span<const sf::Vertex>{_batched_vertices.data(), _batched_vertices.size()}, sf::PrimitiveType::Triangles, states);
#else
   target.draw(_batched_vertices.data(), _batched_vertices.size(), sf::PrimitiveType::Triangles, states);
#endif

#ifdef DEVELOPMENT_MODE
   DrawCallCounter::tilemap_draw_calls++;
   const auto animated_vertex_count = _batched_vertices.size() - animated_start;
   if (animated_vertex_count > 0)
   {
      DrawCallCounter::countAnimatedTilePixels(target, view, _batched_vertices.data() + animated_start, animated_vertex_count);
   }
#endif
}

const std::string& TileMap::getLayerName() const
{
   return _layer_name;
}

void TileMap::draw(sf::RenderTarget& target, sf::RenderStates states) const
{
   if (!_visible)
   {
      return;
   }

   if (_blend_mode.has_value())
   {
      states.blendMode = _blend_mode.value();
   }

   states.texture = _texture_map.get();
#ifdef DEVELOPMENT_MODE
   DrawCallCounter::beginTileMapLayer(_layer_name + "/" + _tileset_name);
#endif
   drawVertices(target, states);
#ifdef DEVELOPMENT_MODE
   DrawCallCounter::endTileMapLayer();
#endif
}

bool TileMap::dumpToPng(const std::filesystem::path& output_path) const
{
   if (!_texture_map)
   {
      std::cerr << "TileMap::dumpToPng - no texture.\n";
      return false;
   }

   // include all animation frames currently visible on the layer, independent of any camera.
   std::vector<sf::Vertex> animated_vertices;
   for (const auto& [block_y, row] : _animated_blocks)
   {
      for (const auto& [block_x, tiles] : row)
      {
         for (const auto& tile : tiles)
         {
            appendAnimatedTile(tile, animated_vertices);
         }
      }
   }

   // determine bounds in pixels
   sf::FloatRect bounds;
   bool first = true;
   const auto extend_bounds = [&bounds, &first](const sf::Vertex& vertex)
   {
      const auto& pos = vertex.position;
      if (first)
      {
         bounds.position = pos;
         bounds.size = pos;
         first = false;
         return;
      }

      bounds.position.x = std::min(bounds.position.x, pos.x);
      bounds.position.y = std::min(bounds.position.y, pos.y);
      bounds.size.x = std::max(bounds.size.x, pos.x);
      bounds.size.y = std::max(bounds.size.y, pos.y);
   };

   for (const auto& [by, row] : _vertices_static_blocks)
   {
      for (const auto& [bx, vertex_array] : row)
      {
         for (std::size_t i = 0; i < vertex_array.getVertexCount(); ++i)
         {
            extend_bounds(vertex_array[i]);
         }
      }
   }
   std::ranges::for_each(animated_vertices, extend_bounds);

   if (first)
   {
      std::cerr << "TileMap::dumpToPng - no vertices found.\n";
      return false;
   }

   // convert bottom-right max extents to actual size
   bounds.size.x -= bounds.position.x;
   bounds.size.y -= bounds.position.y;

   const sf::Vector2u render_size = {static_cast<uint32_t>(std::ceil(bounds.size.x)), static_cast<uint32_t>(std::ceil(bounds.size.y))};

   // create rendertexture
#ifndef DECEPTUS_VRSFML
   sf::RenderTexture render_texture(render_size);

   render_texture.clear(sf::Color::Transparent);

   sf::RenderStates states;
   states.texture = _texture_map.get();
   states.transform.translate(-bounds.position);  // align top-left to (0, 0)

   // draw static tiles
   for (const auto& [by, row] : _vertices_static_blocks)
   {
      for (const auto& [bx, vertex_array] : row)
      {
         render_texture.draw(vertex_array, states);
      }
   }

   // draw animated tiles
   if (!animated_vertices.empty())
   {
      render_texture.draw(animated_vertices.data(), animated_vertices.size(), sf::PrimitiveType::Triangles, states);
   }

   render_texture.display();

   // write to png
   const auto image = render_texture.getTexture().copyToImage();
   if (!image.saveToFile(output_path.string()))
   {
      std::cerr << "TileMap::dumpToPng - failed to save to file.\n";
      return false;
   }

   std::cout << "TileMap::dumpToPng - saved to " << output_path << "\n";
   return true;
#else
   return false;
#endif
}

void TileMap::draw(
   sf::RenderTarget& color,
   sf::RenderTarget& normal,
   sf::RenderStates states,
   const std::optional<sf::View>& normal_view,
   const std::vector<sf::FloatRect>& normal_clip_rects_px
) const
{
   if (!_visible)
   {
      return;
   }

   states.texture = _texture_map.get();

   if (_blend_mode.has_value())
   {
      states.blendMode = _blend_mode.value();
   }

#ifdef DEVELOPMENT_MODE
   DrawCallCounter::beginTileMapLayer(_layer_name + "/" + _tileset_name);
#endif
   drawVertices(color, states);

   // the normal pass writes the same geometry a second time, and the deferred shader only ever
   // multiplies a normal by a light's sprite mask - so a normal the lights cannot reach is shaded
   // for nothing. an empty normal_view means no light reaches the screen at all, which makes the
   // whole second pass dead rather than merely oversized
   if (_normal_map && normal_view.has_value())
   {
      states.texture = _normal_map.get();

      auto normal_states = states;
#ifdef DECEPTUS_VRSFML
      normal_states.view = normal_view.value();
#else
      // the view lives on the target rather than in the states here, so it has to be put back:
      // the normal target is also blitted into outside this pass, and a leftover scissor would
      // clip that too
      const auto restore_view = normal.getView();
      normal.setView(normal_view.value());
#endif

#ifdef DEVELOPMENT_MODE
      DrawCallCounter::beginTileMapNormalPass();
#endif
      drawVertices(normal, normal_states, normal_clip_rects_px);
#ifdef DEVELOPMENT_MODE
      DrawCallCounter::endTileMapNormalPass();
#endif

#ifndef DECEPTUS_VRSFML
      normal.setView(restore_view);
#endif
   }

#ifdef DEVELOPMENT_MODE
   DrawCallCounter::endTileMapLayer();
#endif
}

bool TileMap::isPostLighting() const
{
   return _post_lighting;
}

int TileMap::getZ() const
{
   return _z_index;
}

void TileMap::setZ(int32_t z)
{
   _z_index = z;
}

void TileMap::hideTile(int32_t x, int32_t y)
{
   if (_tile_size_px.x == 0 || _tile_size_px.y == 0)
   {
      return;
   }

   const sf::Vector2f position{
      static_cast<float>(x) * _tile_size_px.x + _layer_position_px.x,
      static_cast<float>(y) * _tile_size_px.y + _layer_position_px.y,
   };
   const auto block = blockForPosition(position);
   if (const auto row = _animated_blocks.find(block.y); row != _animated_blocks.end())
   {
      if (const auto column = row->second.find(block.x); column != row->second.end())
      {
         const auto tile = std::ranges::find_if(
            column->second, [&position](const auto& candidate) { return candidate._vertices.front().position == position; }
         );
         if (tile != column->second.end())
         {
            tile->_visible = false;
            return;
         }
      }
   }

   if (const auto row = _vertices_static_blocks.find(block.y); row != _vertices_static_blocks.end())
   {
      if (const auto column = row->second.find(block.x); column != row->second.end())
      {
         auto& vertices = column->second;
         for (size_t i = 0; i + quad_triangles.size() <= vertices.getVertexCount(); i += quad_triangles.size())
         {
            if (vertices[i].position == position)
            {
               for (size_t vertex = 0; vertex < quad_triangles.size(); ++vertex)
               {
                  vertices[i + vertex].color.a = 0;
               }
               return;
            }
         }
      }
   }
}

std::vector<TileMap::RemovedTile> TileMap::removeTiles(const sf::FloatRect& rect_px)
{
   std::vector<RemovedTile> removed_tiles;

   for (auto& [block_y, row] : _vertices_static_blocks)
   {
      for (auto& [block_x, block_vertices] : row)
      {
         sf::VertexArray kept_vertices;
         kept_vertices.setPrimitiveType(sf::PrimitiveType::Triangles);

         // each tile is stored as the two triangles 0 1 2 and 0 2 3 of its quad
         for (auto vertex_index = 0u; vertex_index + 5 < block_vertices.getVertexCount(); vertex_index += 6)
         {
            const auto& top_left = block_vertices[vertex_index];
            const auto& bottom_right = block_vertices[vertex_index + 2];

            if (rect_px.contains(top_left.position))
            {
               const sf::Vector2i texture_origin{
                  static_cast<int32_t>(std::min(top_left.texCoords.x, bottom_right.texCoords.x)),
                  static_cast<int32_t>(std::min(top_left.texCoords.y, bottom_right.texCoords.y))
               };
               removed_tiles.push_back({top_left.position, {texture_origin, sf::Vector2i(_tile_size_px)}});

               continue;
            }

            for (auto triangle_vertex_index = 0u; triangle_vertex_index < 6; ++triangle_vertex_index)
            {
               kept_vertices.append(block_vertices[vertex_index + triangle_vertex_index]);
            }
         }

         block_vertices = kept_vertices;
      }
   }

   return removed_tiles;
}

const std::shared_ptr<sf::Texture>& TileMap::getTextureMap() const
{
   return _texture_map;
}

const std::shared_ptr<sf::Texture>& TileMap::getNormalMap() const
{
   return _normal_map;
}
