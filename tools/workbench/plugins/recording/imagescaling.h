#pragma once

#include <SFML/Graphics/Image.hpp>

/// \brief shrinks an image by averaging the source pixels each target pixel covers, weighted by
///        how much of them it covers, like ffmpeg's area scaler
///
/// halving 2x scaled tile art returns the identical pixel for every 2x2 block, while text and
/// shader output are antialiased properly; picking one pixel per block would alias both
[[nodiscard]] sf::Image scaleByArea(const sf::Image& image, sf::Vector2u target_size);

/// \brief the size of an image scaled to a width, with the height keeping the aspect ratio and
///        rounded to an even number like ffmpeg's scale=<width>:-2
[[nodiscard]] sf::Vector2u scaledSize(sf::Vector2u size, unsigned target_width);

/// \brief the top left part of an image
[[nodiscard]] sf::Image cropImage(const sf::Image& image, sf::Vector2u target_size);
