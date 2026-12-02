#include "previewtexture.h"

#include <algorithm>

namespace
{
sf::Image shrinkImage(const sf::Image& image, unsigned int step)
{
   const auto source_size = image.getSize();
   const sf::Vector2u shrunk_size{std::max(1u, source_size.x / step), std::max(1u, source_size.y / step)};
   sf::Image shrunk(shrunk_size);

   for (auto y = 0u; y < shrunk_size.y; y++)
   {
      for (auto x = 0u; x < shrunk_size.x; x++)
      {
         shrunk.setPixel({x, y}, image.getPixel({x * step, y * step}));
      }
   }

   return shrunk;
}
}  // namespace

std::optional<PreviewTexture> createPreviewTexture(const sf::Image& image)
{
   const auto size = image.getSize();
   if ((size.x == 0) || (size.y == 0))
   {
      return std::nullopt;
   }

   const auto maximum_size = sf::Texture::getMaximumSize();
   const auto largest_side = std::max(size.x, size.y);
   const auto step = (largest_side + maximum_size - 1) / maximum_size;

   PreviewTexture preview;
   preview._scale = static_cast<float>(step);

   const auto loaded = (step == 1) ? preview._texture.loadFromImage(image) : preview._texture.loadFromImage(shrinkImage(image, step));
   if (!loaded)
   {
      return std::nullopt;
   }

   return preview;
}
