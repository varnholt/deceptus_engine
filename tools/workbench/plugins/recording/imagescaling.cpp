#include "imagescaling.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace
{
constexpr auto channel_count = 4u;
constexpr auto maximum_channel_value = 255L;

/// \brief one source pixel's share of a target pixel along one axis
struct Contribution
{
   unsigned _source_index = 0;
   float _weight = 0.0f;
};

/// \brief for every target pixel along an axis, the source pixels it covers and by how much
std::vector<std::vector<Contribution>> axisContributions(unsigned source_length, unsigned target_length)
{
   const auto scale = static_cast<double>(source_length) / target_length;
   std::vector<std::vector<Contribution>> contributions(target_length);

   for (auto target_index = 0u; target_index < target_length; target_index++)
   {
      const auto begin = target_index * scale;
      const auto end = (target_index + 1) * scale;
      const auto first_source = static_cast<unsigned>(std::floor(begin));
      const auto last_source = std::min(static_cast<unsigned>(std::ceil(end)), source_length);

      for (auto source_index = first_source; source_index < last_source; source_index++)
      {
         const auto covered = std::min(end, source_index + 1.0) - std::max(begin, static_cast<double>(source_index));
         if (covered > 0.0)
         {
            contributions[target_index].push_back({source_index, static_cast<float>(covered / scale)});
         }
      }
   }

   return contributions;
}
}  // namespace

sf::Image scaleByArea(const sf::Image& image, sf::Vector2u target_size)
{
   const auto source_size = image.getSize();
   if (source_size == target_size)
   {
      return image;
   }

   const auto* source_pixels = image.getPixelsPtr();
   const auto horizontal = axisContributions(source_size.x, target_size.x);
   const auto vertical = axisContributions(source_size.y, target_size.y);

   // horizontal pass into floating point rows, so the vertical pass does not round twice
   std::vector<float> narrowed(static_cast<std::size_t>(target_size.x) * source_size.y * channel_count);
   for (auto row = 0u; row < source_size.y; row++)
   {
      for (auto column = 0u; column < target_size.x; column++)
      {
         auto* target = &narrowed[((static_cast<std::size_t>(row) * target_size.x) + column) * channel_count];
         for (const auto& contribution : horizontal[column])
         {
            const auto* source =
               source_pixels + (((static_cast<std::size_t>(row) * source_size.x) + contribution._source_index) * channel_count);
            for (auto channel = 0u; channel < channel_count; channel++)
            {
               target[channel] += source[channel] * contribution._weight;
            }
         }
      }
   }

   sf::Image scaled(target_size);
   auto* const target_pixels = const_cast<std::uint8_t*>(scaled.getPixelsPtr());
   for (auto row = 0u; row < target_size.y; row++)
   {
      for (auto column = 0u; column < target_size.x; column++)
      {
         std::array<float, channel_count> sums{};
         for (const auto& contribution : vertical[row])
         {
            const auto* source =
               &narrowed[((static_cast<std::size_t>(contribution._source_index) * target_size.x) + column) * channel_count];
            for (auto channel = 0u; channel < channel_count; channel++)
            {
               sums[channel] += source[channel] * contribution._weight;
            }
         }

         auto* target = target_pixels + (((static_cast<std::size_t>(row) * target_size.x) + column) * channel_count);
         for (auto channel = 0u; channel < channel_count; channel++)
         {
            target[channel] = static_cast<std::uint8_t>(std::clamp(std::lround(sums[channel]), 0L, maximum_channel_value));
         }
      }
   }

   return scaled;
}

sf::Vector2u scaledSize(sf::Vector2u size, unsigned target_width)
{
   const auto exact_height = static_cast<double>(size.y) * target_width / size.x;
   const auto even_height = static_cast<unsigned>(std::lround(exact_height / 2.0)) * 2u;
   return {target_width, std::max(even_height, 2u)};
}

sf::Image cropImage(const sf::Image& image, sf::Vector2u target_size)
{
   if (image.getSize() == target_size)
   {
      return image;
   }

   sf::Image cropped(target_size);
   static_cast<void>(cropped.copy(image, {0, 0}, {{0, 0}, {static_cast<int>(target_size.x), static_cast<int>(target_size.y)}}));
   return cropped;
}
