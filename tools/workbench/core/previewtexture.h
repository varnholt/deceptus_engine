#pragma once

#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Texture.hpp>

#include <optional>

/// \brief a gpu copy of an image for display, shrunk when the image exceeds the texture limit
///
/// level textures can be larger than the gpu accepts, so the preview keeps every n-th pixel
/// instead; `_scale` maps preview pixels back to image pixels
struct PreviewTexture
{
   sf::Texture _texture;
   float _scale = 1.0f;
};

[[nodiscard]] std::optional<PreviewTexture> createPreviewTexture(const sf::Image& image);
