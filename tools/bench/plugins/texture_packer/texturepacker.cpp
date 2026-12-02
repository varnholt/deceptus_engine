#include "texturepacker.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>

#include "imagefilename.h"

namespace
{
constexpr std::uint32_t crc32_polynomial = 0xEDB88320;
constexpr std::array<int, 5> candidate_atlas_widths{512, 1024, 2048, 4096, 8192};

std::array<std::uint32_t, 256> createCrc32Table()
{
   std::array<std::uint32_t, 256> table{};

   for (std::uint32_t byte_value = 0; byte_value < 256; ++byte_value)
   {
      auto crc = byte_value;
      for (auto bit = 0; bit < 8; ++bit)
      {
         crc = ((crc & 1u) != 0) ? ((crc >> 1) ^ crc32_polynomial) : (crc >> 1);
      }
      table[byte_value] = crc;
   }

   return table;
}

/// the checksum feeds each pixel's bytes in blue, green, red, alpha order: that is how the qt
/// version read its 0xAARRGGBB pixels, and the checksum decides each block's slot in the atlas,
/// so any other order would renumber the blocks of every atlas packed so far
std::uint32_t calculateCrc32(const sf::Image& image)
{
   static const auto table = createCrc32Table();
   auto crc = 0xFFFFFFFFu;

   const auto feed = [&crc](std::uint8_t byte_value) { crc = table[(crc ^ byte_value) & 0xFFu] ^ (crc >> 8); };

   const auto size = image.getSize();
   for (auto y = 0u; y < size.y; ++y)
   {
      for (auto x = 0u; x < size.x; ++x)
      {
         const auto pixel = image.getPixel({x, y});
         feed(pixel.b);
         feed(pixel.g);
         feed(pixel.r);
         feed(pixel.a);
      }
   }

   return crc ^ 0xFFFFFFFFu;
}

/// pixels past the source border read as transparent black, as qt's QImage::copy filled them
sf::Image copyBlock(const sf::Image& source, unsigned int left, unsigned int top, unsigned int block_size)
{
   sf::Image block({block_size, block_size}, sf::Color::Transparent);
   const auto source_size = source.getSize();

   for (auto y = 0u; (y < block_size) && (top + y < source_size.y); ++y)
   {
      for (auto x = 0u; (x < block_size) && (left + x < source_size.x); ++x)
      {
         block.setPixel({x, y}, source.getPixel({left + x, top + y}));
      }
   }

   return block;
}

bool hasVisiblePixel(const sf::Image& block)
{
   const auto size = block.getSize();
   for (auto y = 0u; y < size.y; ++y)
   {
      for (auto x = 0u; x < size.x; ++x)
      {
         if (block.getPixel({x, y}).a != 0)
         {
            return true;
         }
      }
   }

   return false;
}
}  // namespace

TexturePacker::TexturePacker(Logger logger) : _log(std::move(logger))
{
}

bool TexturePacker::load(const std::filesystem::path& path)
{
   _unique_blocks.clear();
   _source_path = path;
   return _source_image.loadFromFile(path);
}

void TexturePacker::setBlockSize(int block_size)
{
   _block_size = block_size;
}

void TexturePacker::pack()
{
   _unique_blocks.clear();

   const auto source_size = _source_image.getSize();
   const auto block_size = static_cast<unsigned int>(_block_size);
   const auto blocks_across = static_cast<unsigned int>(std::ceil(source_size.x / static_cast<float>(_block_size)));
   const auto blocks_down = static_cast<unsigned int>(std::ceil(source_size.y / static_cast<float>(_block_size)));

   for (auto block_y = 0u; block_y < blocks_down; block_y++)
   {
      for (auto block_x = 0u; block_x < blocks_across; block_x++)
      {
         auto block = copyBlock(_source_image, block_x * block_size, block_y * block_size, block_size);
         if (!hasVisiblePixel(block))
         {
            continue;
         }

         const BlockRect rect{
            static_cast<std::int32_t>(block_x * block_size), static_cast<std::int32_t>(block_y * block_size), _block_size, _block_size
         };

         const auto checksum = calculateCrc32(block);
         auto existing_block = _unique_blocks.find(checksum);

         if (existing_block == _unique_blocks.end())
         {
            _unique_blocks.emplace(checksum, UniqueBlock{{rect}, std::move(block)});
         }
         else
         {
            _log(std::format("duplicate block found at {}x{}", block_x, block_y));
            existing_block->second._rects.push_back(rect);
         }
      }
   }
}

bool TexturePacker::writeAtlas(const std::filesystem::path& output_directory)
{
   const auto block_count = _unique_blocks.size();
   _log(std::format("quad count: {}", block_count));

   // the width is chosen as though the atlas were still square, which is what keeps every atlas
   // packed before the height was trimmed laid out exactly as it was: the runtime derives a quad's
   // column from (index * quad_width) % texture_width, so changing the width would renumber every
   // quad and invalidate the uv file that ships next to the texture
   const auto square_fit = std::ranges::find_if(
      candidate_atlas_widths,
      [&](auto atlas_width)
      {
         const auto blocks_per_row = static_cast<std::size_t>(atlas_width / _block_size);
         return (blocks_per_row * blocks_per_row >= block_count);
      }
   );

   auto atlas_width = candidate_atlas_widths.back();
   if (square_fit == candidate_atlas_widths.end())
   {
      // no square would have held them all, but the atlas does not have to be square any more, so
      // the widest candidate plus however many rows it takes is a perfectly good answer
      _log(std::format("no square fits {} quads; using the widest candidate and growing the rows instead", block_count));
   }
   else
   {
      atlas_width = *square_fit;
   }

   // the width has to hold a whole number of quads per row, but the height only has to reach the
   // last row that is actually filled. emitting a square here left the catacombs atlas at
   // 8192x8192 with just 34 of its 128 rows used - 256 MB of texture for 68 MB of content.
   // the runtime derives a quad's column from (index * quad_width) % texture_width and its row by
   // wrapping, so the height never enters the index maths and is free to shrink
   const auto blocks_per_row = static_cast<std::size_t>(atlas_width / _block_size);
   const auto row_count = (block_count + blocks_per_row - 1) / blocks_per_row;
   const auto atlas_height = static_cast<unsigned int>(row_count) * static_cast<unsigned int>(_block_size);

   if (atlas_height == 0)
   {
      _log("the texture holds no visible pixels, nothing to pack");
      return false;
   }

   _log(std::format("picking a {}x{} texture", atlas_width, atlas_height));

   sf::Image atlas({static_cast<unsigned int>(atlas_width), atlas_height}, sf::Color::Transparent);

   const auto base_name = fileBaseName(_source_path);
   const auto uv_path = output_directory / (base_name + "_tiles.uv");
   _log(std::format("dumping uvs to: {}", uv_path.string()));

   std::ofstream uv_file(uv_path);
   auto slot_x = 0u;
   auto slot_y = 0u;
   auto block_index = 0;

   for (const auto& [checksum, block] : _unique_blocks)
   {
      if (!atlas.copy(block._pixels, {slot_x, slot_y}))
      {
         _log("copying a block into the atlas failed");
         return false;
      }

      slot_x += static_cast<unsigned int>(_block_size);
      if (slot_x == static_cast<unsigned int>(atlas_width))
      {
         slot_x = 0;
         slot_y += static_cast<unsigned int>(_block_size);
      }

      for (const auto& rect : block._rects)
      {
         uv_file << block_index << ";" << rect._x << ";" << rect._y << ";" << rect._w << ";" << rect._h << std::endl;
      }

      block_index++;
   }

   uv_file.close();

   const auto atlas_path = output_directory / (base_name + "_tiles.png");
   _log(std::format("dumping texture to: {}", atlas_path.string()));

   if (!atlas.saveToFile(atlas_path))
   {
      _log("saving failed");
      return false;
   }

   _log("done!");
   return true;
}

const sf::Image& TexturePacker::sourceImage() const
{
   return _source_image;
}

const std::map<std::uint32_t, TexturePacker::UniqueBlock>& TexturePacker::uniqueBlocks() const
{
   return _unique_blocks;
}
