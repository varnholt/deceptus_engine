#include "layerrasterizer.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <unordered_map>

namespace
{
// tiled keeps a tile's orientation in the top bits of its id
constexpr std::uint32_t flipped_horizontally_flag = 0x80000000u;
constexpr std::uint32_t flipped_vertically_flag = 0x40000000u;
constexpr std::uint32_t flipped_diagonally_flag = 0x20000000u;
constexpr std::uint32_t tile_id_mask = ~(flipped_horizontally_flag | flipped_vertically_flag | flipped_diagonally_flag);

constexpr std::uint32_t channel_maximum = 255u;
constexpr std::uint32_t division_rounding_offset = 128u;
constexpr std::uint32_t bits_per_channel = 8u;

// x / 255 rounded to nearest, in pillow's integer form so the results match it bit for bit
std::uint8_t divideBy255Rounded(std::uint32_t value)
{
   const auto offset_value = value + division_rounding_offset;
   return static_cast<std::uint8_t>(((offset_value >> bits_per_channel) + offset_value) >> bits_per_channel);
}

std::uint8_t blendChannel(std::uint8_t destination, std::uint8_t source, std::uint8_t alpha)
{
   return divideBy255Rounded((destination * (channel_maximum - alpha)) + (source * alpha));
}

// like pillow's crop, the parts of the rectangle outside the atlas stay transparent
sf::Image cropTile(const TileSet& tile_set, std::uint32_t tile_id)
{
   const auto local_id = tile_id - tile_set._first_tile_id;
   const auto column = local_id % tile_set._columns;
   const auto row = local_id / tile_set._columns;
   const sf::Vector2u top_left{
      tile_set._margin + (column * (tile_set._tile_size.x + tile_set._spacing)),
      tile_set._margin + (row * (tile_set._tile_size.y + tile_set._spacing))
   };

   const auto atlas_size = tile_set._atlas.getSize();
   sf::Image tile(tile_set._tile_size, sf::Color::Transparent);

   for (auto y = 0u; (y < tile_set._tile_size.y) && (top_left.y + y < atlas_size.y); y++)
   {
      for (auto x = 0u; (x < tile_set._tile_size.x) && (top_left.x + x < atlas_size.x); x++)
      {
         tile.setPixel({x, y}, tile_set._atlas.getPixel({top_left.x + x, top_left.y + y}));
      }
   }

   return tile;
}

sf::Image transposeImage(const sf::Image& image)
{
   const auto size = image.getSize();
   sf::Image transposed({size.y, size.x}, sf::Color::Transparent);

   for (auto y = 0u; y < size.y; y++)
   {
      for (auto x = 0u; x < size.x; x++)
      {
         transposed.setPixel({y, x}, image.getPixel({x, y}));
      }
   }

   return transposed;
}

// tiled's order: the diagonal flip first, then the horizontal, then the vertical one
sf::Image orientTile(sf::Image tile, std::uint32_t tile_id_with_flags)
{
   if ((tile_id_with_flags & flipped_diagonally_flag) != 0)
   {
      tile = transposeImage(tile);
   }

   if ((tile_id_with_flags & flipped_horizontally_flag) != 0)
   {
      tile.flipHorizontally();
   }

   if ((tile_id_with_flags & flipped_vertically_flag) != 0)
   {
      tile.flipVertically();
   }

   return tile;
}

// tiles reaching past the image's right or bottom edge are clipped
void pasteTile(sf::Image& image, const sf::Image& tile, const sf::Vector2u& position)
{
   const auto image_size = image.getSize();
   const auto tile_size = tile.getSize();
   const auto visible_width = std::min(tile_size.x, image_size.x - position.x);
   const auto visible_height = std::min(tile_size.y, image_size.y - position.y);

   for (auto y = 0u; y < visible_height; y++)
   {
      for (auto x = 0u; x < visible_width; x++)
      {
         const auto source = tile.getPixel({x, y});

         // blending with alpha 0 gives the destination back exactly, so those pixels are skipped
         if (source.a == 0)
         {
            continue;
         }

         const sf::Vector2u image_position{position.x + x, position.y + y};
         const auto destination = image.getPixel(image_position);
         image.setPixel(
            image_position,
            {blendChannel(destination.r, source.r, source.a),
             blendChannel(destination.g, source.g, source.a),
             blendChannel(destination.b, source.b, source.a),
             blendChannel(destination.a, source.a, source.a)}
         );
      }
   }
}
}  // namespace

std::expected<RasterizedLayer, std::string> rasterizeLayer(const TileMapFile& map, const TileLayer& layer)
{
   const auto tile_ids = readTileIds(layer);
   if (!tile_ids.has_value())
   {
      return std::unexpected(tile_ids.error());
   }

   const auto map_width = map._size_in_tiles.x;
   const auto expected_tile_count = static_cast<std::size_t>(map_width) * map._size_in_tiles.y;
   if (tile_ids->size() != expected_tile_count)
   {
      return std::unexpected(std::format("expected {} tiles in layer '{}', got {}", expected_tile_count, layer._name, tile_ids->size()));
   }

   const sf::Vector2u image_size{map_width * map._tile_size.x, map._size_in_tiles.y * map._tile_size.y};
   RasterizedLayer rasterized{._image = sf::Image(image_size, sf::Color::Transparent)};

   std::unordered_map<std::uint32_t, sf::Image> oriented_tiles;

   for (std::size_t cell_index = 0; cell_index < tile_ids->size(); ++cell_index)
   {
      const auto tile_id_with_flags = (*tile_ids)[cell_index];
      if (tile_id_with_flags == 0)
      {
         continue;
      }

      auto oriented_tile = oriented_tiles.find(tile_id_with_flags);
      if (oriented_tile == oriented_tiles.end())
      {
         const auto tile_id = tile_id_with_flags & tile_id_mask;
         const auto tile_set =
            std::ranges::find_if(map._tile_sets, [tile_id](const auto& candidate) { return candidate.containsTileId(tile_id); });
         if (tile_set == map._tile_sets.end())
         {
            return std::unexpected(std::format("no tileset holds tile id {}", tile_id));
         }

         oriented_tile = oriented_tiles.emplace(tile_id_with_flags, orientTile(cropTile(*tile_set, tile_id), tile_id_with_flags)).first;
      }

      const auto cell = static_cast<std::uint32_t>(cell_index);
      pasteTile(rasterized._image, oriented_tile->second, {(cell % map_width) * map._tile_size.x, (cell / map_width) * map._tile_size.y});
      rasterized._drawn_tile_count++;
   }

   rasterized._unique_tile_count = oriented_tiles.size();
   return rasterized;
}
