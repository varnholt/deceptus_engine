#include "tmxtools.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <charconv>
#include <iostream>
#include <locale>
#include <sstream>

namespace
{
constexpr uint32_t horizontal_flip = 0x80000000u;
constexpr uint32_t vertical_flip = 0x40000000u;
constexpr uint32_t diagonal_flip = 0x20000000u;
}  // namespace

int32_t TmxTools::tileId(int32_t gid)
{
   return static_cast<int32_t>(static_cast<uint32_t>(gid) & 0x0fffffffu);
}

std::array<float, 2> TmxTools::transformTilePoint(int32_t gid, float x, float y, float width, float height)
{
   const auto encoded_gid = static_cast<uint32_t>(gid);
   if (encoded_gid & diagonal_flip)
   {
      std::swap(x, y);
      if (width != height)
      {
         x *= width / height;
         y *= height / width;
      }
   }
   return {encoded_gid & horizontal_flip ? width - x : x, encoded_gid & vertical_flip ? height - y : y};
}

bool TmxTools::reversesTileWinding(int32_t gid)
{
   constexpr auto flip_mask = horizontal_flip | vertical_flip | diagonal_flip;
   return std::popcount(static_cast<uint32_t>(gid) & flip_mask) % 2 != 0;
}

std::optional<std::vector<int32_t>> TmxTools::parseTileCsv(std::string_view csv, uint32_t width, uint32_t height)
{
   const auto tile_count = static_cast<uint64_t>(width) * height;
   constexpr std::string_view whitespace = " \t\r\n";
   std::vector<int32_t> tiles;
   while (!csv.empty())
   {
      const auto start = csv.find_first_not_of(whitespace);
      if (start == std::string_view::npos)
      {
         break;
      }

      csv.remove_prefix(start);
      uint32_t tile_id = 0;
      const auto [end, error] = std::from_chars(csv.data(), csv.data() + csv.size(), tile_id);
      if (error != std::errc{} || tiles.size() >= tile_count)
      {
         return std::nullopt;
      }

      // preserve the full GID, including transform flags, in the engine's existing tile storage.
      tiles.push_back(static_cast<int32_t>(tile_id));
      csv.remove_prefix(end - csv.data());
      const auto separator = csv.find_first_not_of(whitespace);
      if (separator == std::string_view::npos)
      {
         break;
      }
      if (csv[separator] != ',')
      {
         return std::nullopt;
      }
      csv.remove_prefix(separator + 1);
   }

   if (tiles.size() != tile_count)
   {
      return std::nullopt;
   }
   return tiles;
}

std::vector<std::string> TmxTools::split(const std::string& points, char splitChar)
{
   std::vector<std::string> elements;
   std::istringstream parseStream(points);
   std::string tmp;
   while (std::getline(parseStream, tmp, splitChar))
   {
      elements.push_back(tmp);
   }

   return elements;
}

void TmxTools::ltrim(std::string& s)
{
   s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](int ch) { return !std::isspace(ch); }));
}

void TmxTools::rtrim(std::string& s)
{
   s.erase(std::find_if(s.rbegin(), s.rend(), [](int ch) { return !std::isspace(ch); }).base(), s.end());
}

void TmxTools::trim(std::string& s)
{
   ltrim(s);
   rtrim(s);
}

std::string TmxTools::ltrim_copy(std::string s)
{
   ltrim(s);
   return s;
}

std::string TmxTools::rtrim_copy(std::string s)
{
   rtrim(s);
   return s;
}

std::string TmxTools::trim_copy(std::string s)
{
   trim(s);
   return s;
}

std::array<uint8_t, 4> TmxTools::color(const std::string& c)
{
   uint8_t r, g, b, a;
   uint64_t value = stoul(c.substr(1, 9), nullptr, 16);

   a = (value >> 24) & 0xff;
   r = (value >> 16) & 0xff;
   g = (value >> 8) & 0xff;
   b = (value >> 0) & 0xff;

   return {r, g, b, a};
}

std::array<std::string, 2> TmxTools::splitPair(const std::string& points, char splitChar)
{
   std::array<std::string, 2> pairs;
   std::istringstream parseStream(points);
   std::string tmp;
   auto i = 0;
   while (std::getline(parseStream, tmp, splitChar))
   {
      pairs[i++] = tmp;

      if (i == 2)
      {
         break;
      }
   }

   return pairs;
}
