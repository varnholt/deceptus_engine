#include "normalmapgenerator.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <vector>

// the arithmetic follows the numpy/scipy script this replaces operation by operation, in double
// precision and in the same order, so the generated maps are identical to the ones it wrote

namespace
{
constexpr auto detail_sigma = 0.5;
constexpr auto bevel_sigma = 1.6;

// scipy's gaussian_filter defaults: the kernel reaches four standard deviations, rounded
constexpr auto kernel_truncation = 4.0;
constexpr auto kernel_radius_rounding = 0.5;
constexpr auto gaussian_exponent_factor = -0.5;

// itu-r bt.601 luma weights
constexpr auto red_luma_weight = 0.299;
constexpr auto green_luma_weight = 0.587;
constexpr auto blue_luma_weight = 0.114;

constexpr auto channel_maximum = 255.0;
constexpr auto minimum_detail_weight = 1e-3;
constexpr auto weight_floor = 1e-6;
constexpr auto central_difference_scale = 0.5;
constexpr auto flat_normal_z = 127.0;
constexpr auto normal_encoding_scale = 127.0;
constexpr auto normal_encoding_offset = 128.0;

/// \brief one value per pixel of a single tile, row major
struct TilePlane
{
   explicit TilePlane(std::uint32_t tile_size) : _tile_size(static_cast<int>(tile_size)), _values(tile_size * tile_size)
   {
   }

   [[nodiscard]] double at(int x, int y) const
   {
      return _values[static_cast<std::size_t>((y * _tile_size) + x)];
   }

   // every filter replicates the tile's border instead of reading the neighbouring tile
   [[nodiscard]] double clampedAt(int x, int y) const
   {
      return at(std::clamp(x, 0, _tile_size - 1), std::clamp(y, 0, _tile_size - 1));
   }

   void set(int x, int y, double value)
   {
      _values[static_cast<std::size_t>((y * _tile_size) + x)] = value;
   }

   int _tile_size = 0;           //!< edge length in pixels
   std::vector<double> _values;  //!< row major values
};

struct BlurKernels
{
   std::vector<double> _detail;  //!< kernel for the surface detail
   std::vector<double> _bevel;   //!< kernel for the silhouette dome
};

std::vector<double> createGaussianKernel(double sigma)
{
   const auto radius = static_cast<int>((kernel_truncation * sigma) + kernel_radius_rounding);
   const auto exponent_factor = gaussian_exponent_factor / (sigma * sigma);

   std::vector<double> kernel;
   for (auto offset = -radius; offset <= radius; offset++)
   {
      kernel.push_back(std::exp(exponent_factor * static_cast<double>(offset * offset)));
   }

   auto sum = 0.0;
   for (const auto weight : kernel)
   {
      sum += weight;
   }

   for (auto& weight : kernel)
   {
      weight /= sum;
   }

   return kernel;
}

// scipy's symmetric correlation: the centre first, then each pair of mirrored neighbours from
// the outermost inwards
TilePlane blurAlongAxis(const TilePlane& plane, const std::vector<double>& kernel, const sf::Vector2i& step)
{
   const auto radius = static_cast<int>(kernel.size() / 2);
   TilePlane blurred(static_cast<std::uint32_t>(plane._tile_size));

   for (auto y = 0; y < plane._tile_size; y++)
   {
      for (auto x = 0; x < plane._tile_size; x++)
      {
         auto sum = plane.at(x, y) * kernel[radius];
         for (auto distance = radius; distance > 0; distance--)
         {
            const auto before = plane.clampedAt(x - (distance * step.x), y - (distance * step.y));
            const auto after = plane.clampedAt(x + (distance * step.x), y + (distance * step.y));
            sum += (before + after) * kernel[radius - distance];
         }
         blurred.set(x, y, sum);
      }
   }

   return blurred;
}

// scipy filters the rows axis before the columns axis
TilePlane blurTile(const TilePlane& plane, const std::vector<double>& kernel)
{
   return blurAlongAxis(blurAlongAxis(plane, kernel, {0, 1}), kernel, {1, 0});
}

double horizontalGradient(const TilePlane& plane, int x, int y)
{
   return (plane.clampedAt(x + 1, y) - plane.clampedAt(x - 1, y)) * central_difference_scale;
}

double verticalGradient(const TilePlane& plane, int x, int y)
{
   return (plane.clampedAt(x, y + 1) - plane.clampedAt(x, y - 1)) * central_difference_scale;
}

sf::Vector2u imagePosition(const sf::Vector2u& tile_origin, int x, int y)
{
   return {tile_origin.x + static_cast<unsigned int>(x), tile_origin.y + static_cast<unsigned int>(y)};
}

// rounds half to even like numpy's round, then clamps to a channel
std::uint8_t encodeNormalComponent(double component)
{
   const auto encoded = std::nearbyint((component * normal_encoding_scale) + normal_encoding_offset);
   return static_cast<std::uint8_t>(std::clamp(encoded, 0.0, channel_maximum));
}

void generateTileNormals(
   const sf::Image& diffuse,
   sf::Image& normal_map,
   const sf::Vector2u& tile_origin,
   const NormalMapSettings& settings,
   const BlurKernels& kernels
)
{
   TilePlane weighted_luminance(settings._tile_size);
   TilePlane coverage(settings._tile_size);

   for (auto y = 0; y < coverage._tile_size; y++)
   {
      for (auto x = 0; x < coverage._tile_size; x++)
      {
         const auto pixel = diffuse.getPixel(imagePosition(tile_origin, x, y));
         const auto luminance = (red_luma_weight * pixel.r) + (green_luma_weight * pixel.g) + (blue_luma_weight * pixel.b);
         const auto pixel_coverage = pixel.a / channel_maximum;
         weighted_luminance.set(x, y, luminance * pixel_coverage);
         coverage.set(x, y, pixel_coverage);
      }
   }

   // a plain blur would drag the height down to zero across every silhouette and drown the
   // surface detail in one huge edge gradient. weighting by coverage extends the interior
   // height outwards instead, which leaves the silhouette to the bevel term below.
   const auto weighted_height = blurTile(weighted_luminance, kernels._detail);
   const auto weight = blurTile(coverage, kernels._detail);

   TilePlane surface_height(settings._tile_size);
   for (auto y = 0; y < surface_height._tile_size; y++)
   {
      for (auto x = 0; x < surface_height._tile_size; x++)
      {
         const auto pixel_weight = weight.at(x, y);
         const auto height =
            (pixel_weight > minimum_detail_weight) ? (weighted_height.at(x, y) / std::max(pixel_weight, weight_floor)) : 0.0;
         surface_height.set(x, y, height);
      }
   }

   // a fully opaque tile blurs to a constant, so its bevel gradient is zero and the tile stays
   // flat - no embossed grid where solid tiles meet in the level
   const auto dome_height = blurTile(coverage, kernels._bevel);

   for (auto y = 0; y < surface_height._tile_size; y++)
   {
      for (auto x = 0; x < surface_height._tile_size; x++)
      {
         const auto normal_x = (settings._detail_gain * horizontalGradient(surface_height, x, y)) -
                               (settings._bevel_gain * horizontalGradient(dome_height, x, y));
         const auto normal_y =
            (settings._detail_gain * verticalGradient(surface_height, x, y)) - (settings._bevel_gain * verticalGradient(dome_height, x, y));
         const auto normal_z = flat_normal_z;
         const auto length = std::sqrt((normal_x * normal_x) + (normal_y * normal_y) + (normal_z * normal_z));

         const auto image_position = imagePosition(tile_origin, x, y);
         normal_map.setPixel(
            image_position,
            {encodeNormalComponent(normal_x / length),
             encodeNormalComponent(normal_y / length),
             encodeNormalComponent(normal_z / length),
             diffuse.getPixel(image_position).a}
         );
      }
   }
}
}  // namespace

std::expected<sf::Image, std::string> generateNormalMap(const sf::Image& diffuse, const NormalMapSettings& settings)
{
   const auto size = diffuse.getSize();
   const auto tile_size = settings._tile_size;

   if ((tile_size == 0) || ((size.x % tile_size) != 0) || ((size.y % tile_size) != 0))
   {
      return std::unexpected(std::format("the {}x{} atlas is not made of whole {}px tiles", size.x, size.y, tile_size));
   }

   const BlurKernels kernels{createGaussianKernel(detail_sigma), createGaussianKernel(bevel_sigma)};
   sf::Image normal_map(size, sf::Color::Transparent);

   for (auto tile_top = 0u; tile_top < size.y; tile_top += tile_size)
   {
      for (auto tile_left = 0u; tile_left < size.x; tile_left += tile_size)
      {
         generateTileNormals(diffuse, normal_map, {tile_left, tile_top}, settings, kernels);
      }
   }

   return normal_map;
}

std::filesystem::path
normalMapPath(const std::filesystem::path& diffuse_path, const std::filesystem::path& output_directory, std::string_view suffix)
{
   auto file_name = diffuse_path.stem().string();
   file_name += suffix;
   file_name += diffuse_path.extension().string();
   return output_directory / file_name;
}
