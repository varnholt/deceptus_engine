#pragma once

#include <SFML/Graphics/Image.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

/// \brief strips empty blocks from a texture and folds identical ones into a compact atlas
///
/// the texture is cut into square blocks; fully transparent blocks are dropped and identical
/// blocks are stored once. the result is `<name>_tiles.png` plus `<name>_tiles.uv`, which maps
/// every block position of the original texture to its slot in the atlas.
class TexturePacker
{
public:
   struct BlockRect
   {
      std::int32_t _x{0};
      std::int32_t _y{0};
      std::int32_t _w{0};
      std::int32_t _h{0};
   };

   //! one distinct block and every place it occurs in the source texture
   struct UniqueBlock
   {
      std::vector<BlockRect> _rects;
      sf::Image _pixels;
   };

   static constexpr std::array<int, 8> supported_block_sizes{16, 24, 32, 64, 128, 256, 512, 1024};
   static constexpr auto default_block_size = 512;

   using Logger = std::function<void(const std::string&)>;

   explicit TexturePacker(Logger logger);

   [[nodiscard]] bool load(const std::filesystem::path& path);
   void setBlockSize(int block_size);

   void pack();

   /// \brief writes the atlas and the uv file
   /// \return false when no atlas width can hold the blocks or a file cannot be written
   [[nodiscard]] bool writeAtlas(const std::filesystem::path& output_directory);

   [[nodiscard]] const sf::Image& sourceImage() const;
   [[nodiscard]] const std::map<std::uint32_t, UniqueBlock>& uniqueBlocks() const;

private:
   sf::Image _source_image;
   std::filesystem::path _source_path;
   int _block_size = default_block_size;

   //! keyed by pixel checksum; the key order is the atlas order, so it must never change
   std::map<std::uint32_t, UniqueBlock> _unique_blocks;
   Logger _log;
};
