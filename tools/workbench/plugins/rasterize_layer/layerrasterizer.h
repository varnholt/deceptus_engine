#pragma once

#include <SFML/Graphics/Image.hpp>

#include <cstddef>
#include <expected>
#include <string>

#include "tilemapfile.h"

/// \brief a tile layer drawn into one image
struct RasterizedLayer
{
   sf::Image _image;
   std::size_t _drawn_tile_count = 0;   //!< cells of the layer that hold a tile
   std::size_t _unique_tile_count = 0;  //!< distinct tiles, flip flags included
};

/// \brief draws one tile layer into an image of exactly the map's size with the map origin at 0, 0
///
/// tiled's own rasterizer sizes its canvas from all layers and their pixel offsets, which does
/// not match the world coordinates the engine expects; this one ignores the layer's offset.
/// each tile is mixed in by its alpha in every channel, alpha included, the way pillow's masked
/// paste did it in the python tool this replaces, so the textures stay identical.
/// \return the image, or a message when the layer cannot be drawn
[[nodiscard]] std::expected<RasterizedLayer, std::string> rasterizeLayer(const TileMapFile& map, const TileLayer& layer);
