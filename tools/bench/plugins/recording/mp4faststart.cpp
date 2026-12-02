#include "mp4faststart.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <vector>

namespace
{
using Bytes = std::vector<std::uint8_t>;

// a box starts with its size and its four character type; a size of 1 means a 64 bit size follows
constexpr auto size_field_bytes = 4u;
constexpr auto type_field_bytes = 4u;
constexpr auto large_size_field_bytes = 8u;
constexpr auto box_header_size = size_field_bytes + type_field_bytes;
constexpr auto large_box_header_size = box_header_size + large_size_field_bytes;
constexpr auto full_box_header_size = 4u;  // version and flags
constexpr auto entry_count_bytes = 4u;
constexpr auto chunk_offset_bytes = 4u;
constexpr auto large_chunk_offset_bytes = 8u;
constexpr std::uint32_t large_size_marker = 1;
constexpr std::uint32_t to_end_of_file_marker = 0;

// the boxes on the way from 'moov' down to the chunk offset tables
constexpr std::array<std::string_view, 5> container_types{"moov", "trak", "mdia", "minf", "stbl"};

/// \brief where a box lies in the file and what it is
struct Box
{
   std::size_t _offset = 0;
   std::size_t _size = 0;
   std::size_t _header_size = 0;
   std::string_view _type;
};

std::uint64_t readBigEndian(std::span<const std::uint8_t> bytes)
{
   std::uint64_t value = 0;
   for (const auto byte : bytes)
   {
      value = (value << 8) | byte;
   }
   return value;
}

void writeBigEndian(std::span<std::uint8_t> bytes, std::uint64_t value)
{
   for (auto& byte : bytes | std::views::reverse)
   {
      byte = static_cast<std::uint8_t>(value & 0xFF);
      value >>= 8;
   }
}

/// \brief the boxes that follow each other in data[begin, end)
std::optional<std::vector<Box>> readBoxes(const Bytes& data, std::size_t begin, std::size_t end)
{
   std::vector<Box> boxes;
   auto offset = begin;
   while (offset < end)
   {
      if ((end - offset) < box_header_size)
      {
         return std::nullopt;
      }

      const auto* const header = data.data() + offset;
      auto size = static_cast<std::size_t>(readBigEndian({header, size_field_bytes}));
      auto header_size = box_header_size;
      if (size == large_size_marker)
      {
         if ((end - offset) < large_box_header_size)
         {
            return std::nullopt;
         }
         size = static_cast<std::size_t>(readBigEndian({header + box_header_size, large_size_field_bytes}));
         header_size = large_box_header_size;
      }
      else if (size == to_end_of_file_marker)
      {
         size = end - offset;
      }

      if ((size < header_size) || (size > (end - offset)))
      {
         return std::nullopt;
      }

      boxes.push_back({offset, size, header_size, {reinterpret_cast<const char*>(header + size_field_bytes), type_field_bytes}});
      offset += size;
   }
   return boxes;
}

/// \brief adds the shift to every chunk offset of the 'stco' and 'co64' tables below the box
bool shiftChunkOffsets(Bytes& data, const Box& container, std::uint64_t shift)
{
   const auto children = readBoxes(data, container._offset + container._header_size, container._offset + container._size);
   if (!children.has_value())
   {
      return false;
   }

   for (const auto& child : *children)
   {
      if (std::ranges::contains(container_types, child._type))
      {
         if (!shiftChunkOffsets(data, child, shift))
         {
            return false;
         }
         continue;
      }

      const auto is_32_bit_table = (child._type == "stco");
      if (!is_32_bit_table && (child._type != "co64"))
      {
         continue;
      }

      const auto entry_size = is_32_bit_table ? chunk_offset_bytes : large_chunk_offset_bytes;
      const auto table_begin = child._offset + child._header_size + full_box_header_size;
      const auto entry_count = static_cast<std::size_t>(readBigEndian({data.data() + table_begin, entry_count_bytes}));
      const auto entries_begin = table_begin + entry_count_bytes;
      if ((entries_begin + (entry_count * entry_size)) > (child._offset + child._size))
      {
         return false;
      }

      for (auto entry_index = 0u; entry_index < entry_count; entry_index++)
      {
         const std::span entry{data.data() + entries_begin + (entry_index * entry_size), entry_size};
         const auto shifted_offset = readBigEndian(entry) + shift;
         if (is_32_bit_table && (shifted_offset > std::numeric_limits<std::uint32_t>::max()))
         {
            return false;
         }
         writeBigEndian(entry, shifted_offset);
      }
   }

   return true;
}
}  // namespace

std::expected<void, std::string> moveMovieHeaderToFront(const std::filesystem::path& path)
{
   Bytes data;
   {
      std::ifstream file(path, std::ios::binary);
      data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
      if (!file.eof() && !file)
      {
         return std::unexpected("Could not read " + path.string());
      }
   }

   const auto boxes = readBoxes(data, 0, data.size());
   if (!boxes.has_value())
   {
      return std::unexpected(path.string() + " is not a well formed mp4");
   }

   const auto movie_header = std::ranges::find(*boxes, std::string_view{"moov"}, &Box::_type);
   const auto media_data = std::ranges::find(*boxes, std::string_view{"mdat"}, &Box::_type);
   if ((movie_header == boxes->end()) || (media_data == boxes->end()))
   {
      return std::unexpected(path.string() + " has no movie header or no media data");
   }

   if (movie_header < media_data)
   {
      return {};
   }

   if (!shiftChunkOffsets(data, *movie_header, movie_header->_size))
   {
      return std::unexpected(path.string() + " has chunk offsets that cannot be moved");
   }

   // everything in front of the media data stays in front, the header follows, then the rest
   Bytes rearranged;
   rearranged.reserve(data.size());
   const auto append = [&](const Box& box)
   { rearranged.insert(rearranged.end(), data.begin() + box._offset, data.begin() + box._offset + box._size); };

   std::ranges::for_each(boxes->begin(), media_data, append);
   append(*movie_header);
   std::ranges::for_each(
      std::ranges::subrange(media_data, boxes->end()) |
         std::views::filter([&](const Box& box) { return box._offset != movie_header->_offset; }),
      append
   );

   // written next to the file first, so a failed write leaves the file as it was
   auto rearranged_path = path;
   rearranged_path += ".faststart";
   {
      std::ofstream file(rearranged_path, std::ios::binary | std::ios::trunc);
      file.write(reinterpret_cast<const char*>(rearranged.data()), static_cast<std::streamsize>(rearranged.size()));
      if (!file)
      {
         return std::unexpected("Could not write " + rearranged_path.string());
      }
   }

   std::error_code error;
   std::filesystem::rename(rearranged_path, path, error);
   if (error)
   {
      return std::unexpected("Could not replace " + path.string() + ": " + error.message());
   }

   return {};
}
