#pragma once

#include <SFML/Graphics/Image.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

/// \brief the parameters of a generated normal map
struct NormalMapSettings
{
   static constexpr std::uint32_t default_tile_size = 24;
   static constexpr double default_detail_gain = 7.0;
   static constexpr double default_bevel_gain = 280.0;

   std::uint32_t _tile_size = default_tile_size;  //!< edge length of the atlas' square tiles; no filter crosses a tile border
   double _detail_gain = default_detail_gain;     //!< strength of the relief taken from the diffuse luminance
   double _bevel_gain = default_bevel_gain;       //!< strength of the dome that rounds off sprite silhouettes
};

/// \brief generates a tangent space normal map for a tile atlas
///
/// tiles that sit next to each other in the atlas are usually not neighbours in the level, so
/// every filter is clamped to the tile it belongs to: border pixels are replicated instead of
/// sampled from the next tile, and detail cannot bleed across tiles that never touch on screen.
///
///     atlas                              one tile, filtered on its own
///     +----+----+----+                   +--------+
///     | t0 | t1 | t2 |    ---->          |  clamp | <- border pixels are replicated,
///     +----+----+----+                   |  edges |    never sampled from t1
///     | t3 | t4 | t5 |                   +--------+
///     +----+----+----+
///
/// the normal combines a luminance height field for the surface detail with a dome derived from
/// alpha that rounds off silhouettes; the gains were calibrated against the catacombs maps. the
/// alpha channel is copied from the diffuse.
/// \return the normal map, or a message when the atlas is not made of whole tiles
[[nodiscard]] std::expected<sf::Image, std::string> generateNormalMap(const sf::Image& diffuse, const NormalMapSettings& settings);

/// \brief `<output directory>/<diffuse stem><suffix><diffuse extension>`
///
/// the engine loads `<tileset>_normals.png` next to `<tileset>.png`, which is what the default
/// suffix `_normals` and the diffuse's own directory give
[[nodiscard]] std::filesystem::path
normalMapPath(const std::filesystem::path& diffuse_path, const std::filesystem::path& output_directory, std::string_view suffix);
