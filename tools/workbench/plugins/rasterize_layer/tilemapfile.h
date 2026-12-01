#pragma once

#include <SFML/Graphics/Image.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

/// \brief a tileset of a tmx map with its atlas image loaded
struct TileSet
{
   [[nodiscard]] bool containsTileId(std::uint32_t tile_id) const;

   std::uint32_t _first_tile_id = 0;  //!< global id of the tileset's first tile
   sf::Vector2u _tile_size;           //!< size of one tile in the atlas, in pixels
   std::uint32_t _tile_count = 0;     //!< number of tiles in the atlas
   std::uint32_t _columns = 0;        //!< tiles per atlas row
   std::uint32_t _margin = 0;         //!< pixels between the atlas border and its tiles
   std::uint32_t _spacing = 0;        //!< pixels between neighbouring tiles
   sf::Image _atlas;                  //!< the atlas, with tiled's transparent colour already cleared
};

/// \brief a tile layer of a tmx map; its tiles stay in their text form until the layer is drawn
struct TileLayer
{
   std::string _name;
   std::string _encoding;           //!< the data element's encoding attribute, empty when missing
   std::string _data;               //!< the data element's text
   bool _has_pixel_offset = false;  //!< the layer sets offsetx or offsety
};

/// \brief the parts of a tmx map needed to draw its tile layers
struct TileMapFile
{
   sf::Vector2u _size_in_tiles;
   sf::Vector2u _tile_size;              //!< the map's grid cell size in pixels
   std::vector<TileSet> _tile_sets;      //!< sorted by their first tile id
   std::vector<TileLayer> _tile_layers;  //!< the map's top level tile layers in file order
};

/// \brief reads a tmx map, its external tilesets and all atlas images
/// \return the map, or a message saying what could not be read
[[nodiscard]] std::expected<TileMapFile, std::string> loadTileMapFile(const std::filesystem::path& path);

/// \brief decodes a layer's tile ids, flip flags included, row by row from the top left
/// \return the ids, or a message when the layer's data cannot be decoded
[[nodiscard]] std::expected<std::vector<std::uint32_t>, std::string> readTileIds(const TileLayer& layer);
