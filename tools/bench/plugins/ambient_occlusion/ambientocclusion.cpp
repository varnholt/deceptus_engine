#include "ambientocclusion.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

#include "imagefilename.h"

namespace
{
// three standard deviations hold all but 0.3% of the curve, invisible once rounded to 8 bits
constexpr auto kernel_extent_in_deviations = 3.0f;

using AlphaPlane = std::vector<float>;

std::vector<float> createGaussianKernel(float softness)
{
   const auto half_width = static_cast<int>(std::ceil(softness * kernel_extent_in_deviations));
   std::vector<float> kernel(static_cast<std::size_t>((2 * half_width) + 1));

   for (auto offset = -half_width; offset <= half_width; offset++)
   {
      kernel[static_cast<std::size_t>(offset + half_width)] = std::exp(-static_cast<float>(offset * offset) / (2.0f * softness * softness));
   }

   const auto sum = std::accumulate(kernel.begin(), kernel.end(), 0.0f);
   std::ranges::transform(kernel, kernel.begin(), [sum](auto weight) { return weight / sum; });
   return kernel;
}

bool isCovered(const sf::Image& layer, unsigned int x, unsigned int y)
{
   return layer.getPixel({x, y}).a != 0;
}

/// pixels outside the plane count as transparent, so shadows fade out towards the borders
AlphaPlane blurAlongOneAxis(const AlphaPlane& source, sf::Vector2u size, const std::vector<float>& kernel, bool horizontal)
{
   AlphaPlane blurred(source.size(), 0.0f);
   const auto half_width = static_cast<int>(kernel.size() / 2);
   const auto line_length = static_cast<int>(horizontal ? size.x : size.y);

   for (auto y = 0u; y < size.y; y++)
   {
      for (auto x = 0u; x < size.x; x++)
      {
         const auto position = static_cast<int>(horizontal ? x : y);
         const auto first_offset = std::max(-half_width, -position);
         const auto last_offset = std::min(half_width, line_length - 1 - position);

         auto sum = 0.0f;
         for (auto offset = first_offset; offset <= last_offset; offset++)
         {
            const auto sample_x = horizontal ? (static_cast<int>(x) + offset) : static_cast<int>(x);
            const auto sample_y = horizontal ? static_cast<int>(y) : (static_cast<int>(y) + offset);
            sum += kernel[static_cast<std::size_t>(offset + half_width)] *
                   source[(static_cast<std::size_t>(sample_y) * size.x) + static_cast<std::size_t>(sample_x)];
         }

         blurred[(static_cast<std::size_t>(y) * size.x) + x] = sum;
      }
   }

   return blurred;
}
}  // namespace

sf::Image generateAmbientOcclusion(const sf::Image& layer, const AmbientOcclusionSettings& settings)
{
   const auto size = layer.getSize();

   AlphaPlane shadow(static_cast<std::size_t>(size.x) * size.y, 0.0f);
   for (auto y = 0u; y < size.y; y++)
   {
      for (auto x = 0u; x < size.x; x++)
      {
         if (isCovered(layer, x, y))
         {
            shadow[(static_cast<std::size_t>(y) * size.x) + x] = settings._shadow_alpha;
         }
      }
   }

   if (settings._softness > 0.0f)
   {
      const auto kernel = createGaussianKernel(settings._softness);
      shadow = blurAlongOneAxis(blurAlongOneAxis(shadow, size, kernel, true), size, kernel, false);
   }

   sf::Image occlusion(size, sf::Color::Transparent);
   for (auto y = 0u; y < size.y; y++)
   {
      for (auto x = 0u; x < size.x; x++)
      {
         if (isCovered(layer, x, y))
         {
            continue;
         }

         const auto alpha = std::lround(shadow[(static_cast<std::size_t>(y) * size.x) + x]);
         occlusion.setPixel({x, y}, sf::Color(0, 0, 0, static_cast<std::uint8_t>(std::clamp(alpha, 0l, 255l))));
      }
   }

   return occlusion;
}

std::string ambientOcclusionFileName(const std::filesystem::path& layer_path)
{
   return fileBaseName(layer_path) + "_ao." + fileSuffix(layer_path);
}
