#pragma once

#include <SFML/Graphics/Image.hpp>

#include <cstdint>
#include <filesystem>
#include <string>

struct AmbientOcclusionSettings
{
   //! opacity of the shadow before blurring; 128 is what the level art has always been made with
   std::uint8_t _shadow_alpha = 128;

   //! gaussian standard deviation in pixels; 4.75 reproduces the blur of the former qt tool
   float _softness = 4.75f;
};

/// \brief creates an ambient occlusion texture for a level layer
///
/// every non-transparent pixel of the layer casts a black shadow, the shadow is blurred, and the
/// layer's own pixels are cut out again, so only the shadow spilling into empty space remains.
///
/// \param layer the rasterized level layer
/// \return black pixels whose alpha holds the occlusion, the same size as the layer
[[nodiscard]] sf::Image generateAmbientOcclusion(const sf::Image& layer, const AmbientOcclusionSettings& settings);

/// \brief `level.png` becomes `level_ao.png`; the level batch files expect exactly this name
[[nodiscard]] std::string ambientOcclusionFileName(const std::filesystem::path& layer_path);
