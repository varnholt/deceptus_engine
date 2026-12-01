#include "tilemapfile.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <optional>
#include <ranges>
#include <string_view>

#include "numberparsing.h"
#include "tinyxml2.h"

namespace
{
constexpr auto hexadecimal_base = 16;
constexpr auto hex_digits_per_channel = 2;
constexpr std::string_view csv_whitespace = " \t\r\n";

std::optional<std::uint32_t> readUnsignedAttribute(const tinyxml2::XMLElement& element, const char* name)
{
   auto value = 0u;
   if (element.QueryUnsignedAttribute(name, &value) != tinyxml2::XML_SUCCESS)
   {
      return std::nullopt;
   }

   return value;
}

std::string readTextAttribute(const tinyxml2::XMLElement& element, const char* name)
{
   const auto* value = element.Attribute(name);
   return (value != nullptr) ? std::string{value} : std::string{};
}

std::optional<std::uint8_t> parseHexChannel(std::string_view hex_colour, std::size_t channel_index)
{
   const auto first_digit = channel_index * hex_digits_per_channel;
   if (first_digit + hex_digits_per_channel > hex_colour.size())
   {
      return std::nullopt;
   }

   auto channel = std::uint8_t{};
   const auto* begin = hex_colour.data() + first_digit;
   const auto* end = begin + hex_digits_per_channel;
   const auto [parsed_end, error] = std::from_chars(begin, end, channel, hexadecimal_base);

   if ((error != std::errc{}) || (parsed_end != end))
   {
      return std::nullopt;
   }

   return channel;
}

// tiled writes the colour as `rrggbb`, older versions with a leading `#`
std::optional<sf::Color> parseTransparentColour(std::string_view hex_colour)
{
   if (hex_colour.starts_with('#'))
   {
      hex_colour.remove_prefix(1);
   }

   const auto red = parseHexChannel(hex_colour, 0);
   const auto green = parseHexChannel(hex_colour, 1);
   const auto blue = parseHexChannel(hex_colour, 2);

   if (!red.has_value() || !green.has_value() || !blue.has_value())
   {
      return std::nullopt;
   }

   return sf::Color{*red, *green, *blue};
}

// every pixel of that colour becomes fully transparent, whatever its alpha was
void clearTransparentColour(sf::Image& atlas, const sf::Color& transparent_colour)
{
   const auto size = atlas.getSize();

   for (auto y = 0u; y < size.y; y++)
   {
      for (auto x = 0u; x < size.x; x++)
      {
         const auto pixel = atlas.getPixel({x, y});
         if ((pixel.r == transparent_colour.r) && (pixel.g == transparent_colour.g) && (pixel.b == transparent_colour.b))
         {
            atlas.setPixel({x, y}, sf::Color::Transparent);
         }
      }
   }
}

std::expected<sf::Image, std::string> loadAtlas(const tinyxml2::XMLElement& image_element, const std::filesystem::path& base_directory)
{
   const auto image_path = base_directory / readTextAttribute(image_element, "source");

   sf::Image atlas;
   if (!atlas.loadFromFile(image_path))
   {
      return std::unexpected(std::format("unable to read tileset image {}", image_path.string()));
   }

   const auto transparent_colour_text = readTextAttribute(image_element, "trans");
   if (transparent_colour_text.empty())
   {
      return atlas;
   }

   const auto transparent_colour = parseTransparentColour(transparent_colour_text);
   if (!transparent_colour.has_value())
   {
      return std::unexpected(std::format("bad transparent colour '{}' in {}", transparent_colour_text, image_path.string()));
   }

   clearTransparentColour(atlas, *transparent_colour);
   return atlas;
}

std::expected<TileSet, std::string>
readTileSet(const tinyxml2::XMLElement& tile_set_element, std::uint32_t first_tile_id, const std::filesystem::path& base_directory)
{
   const auto tile_width = readUnsignedAttribute(tile_set_element, "tilewidth");
   const auto tile_height = readUnsignedAttribute(tile_set_element, "tileheight");
   const auto tile_count = readUnsignedAttribute(tile_set_element, "tilecount");
   const auto columns = readUnsignedAttribute(tile_set_element, "columns");
   const auto name = readTextAttribute(tile_set_element, "name");

   if (!tile_width.has_value() || !tile_height.has_value() || !tile_count.has_value() || !columns.has_value() || (*columns == 0))
   {
      return std::unexpected(std::format("tileset '{}' lacks its tile size, tile count or columns", name));
   }

   const auto* image_element = tile_set_element.FirstChildElement("image");
   if (image_element == nullptr)
   {
      return std::unexpected(std::format("tileset '{}' has no atlas image; image collections are not supported", name));
   }

   auto atlas = loadAtlas(*image_element, base_directory);
   if (!atlas.has_value())
   {
      return std::unexpected(atlas.error());
   }

   TileSet tile_set;
   tile_set._first_tile_id = first_tile_id;
   tile_set._tile_size = {*tile_width, *tile_height};
   tile_set._tile_count = *tile_count;
   tile_set._columns = *columns;
   tile_set._margin = readUnsignedAttribute(tile_set_element, "margin").value_or(0);
   tile_set._spacing = readUnsignedAttribute(tile_set_element, "spacing").value_or(0);
   tile_set._atlas = std::move(*atlas);
   return tile_set;
}

// a map either describes a tileset inline or points to a tsx file whose paths are relative to itself
std::expected<TileSet, std::string>
readMapTileSet(const tinyxml2::XMLElement& map_tile_set_element, const std::filesystem::path& map_directory)
{
   const auto first_tile_id = readUnsignedAttribute(map_tile_set_element, "firstgid");
   if (!first_tile_id.has_value())
   {
      return std::unexpected(std::string{"a tileset lacks its firstgid"});
   }

   const auto* source = map_tile_set_element.Attribute("source");
   if (source == nullptr)
   {
      return readTileSet(map_tile_set_element, *first_tile_id, map_directory);
   }

   const auto tile_set_path = map_directory / source;
   tinyxml2::XMLDocument tile_set_document;
   if (tile_set_document.LoadFile(tile_set_path.string().c_str()) != tinyxml2::XML_SUCCESS)
   {
      return std::unexpected(std::format("unable to read tileset {}", tile_set_path.string()));
   }

   const auto* tile_set_element = tile_set_document.FirstChildElement("tileset");
   if (tile_set_element == nullptr)
   {
      return std::unexpected(std::format("{} is not a tileset", tile_set_path.string()));
   }

   return readTileSet(*tile_set_element, *first_tile_id, tile_set_path.parent_path());
}

TileLayer readTileLayer(const tinyxml2::XMLElement& layer_element)
{
   TileLayer layer;
   layer._name = readTextAttribute(layer_element, "name");
   layer._has_pixel_offset = (layer_element.Attribute("offsetx") != nullptr) || (layer_element.Attribute("offsety") != nullptr);

   if (const auto* data_element = layer_element.FirstChildElement("data"))
   {
      layer._encoding = readTextAttribute(*data_element, "encoding");
      const auto* data_text = data_element->GetText();
      layer._data = (data_text != nullptr) ? std::string{data_text} : std::string{};
   }

   return layer;
}

std::string_view trimCsvEntry(std::string_view entry)
{
   const auto first = entry.find_first_not_of(csv_whitespace);
   if (first == std::string_view::npos)
   {
      return {};
   }

   const auto last = entry.find_last_not_of(csv_whitespace);
   return entry.substr(first, last - first + 1);
}
}  // namespace

bool TileSet::containsTileId(std::uint32_t tile_id) const
{
   return (tile_id >= _first_tile_id) && (tile_id - _first_tile_id < _tile_count);
}

std::expected<TileMapFile, std::string> loadTileMapFile(const std::filesystem::path& path)
{
   tinyxml2::XMLDocument document;
   if (document.LoadFile(path.string().c_str()) != tinyxml2::XML_SUCCESS)
   {
      return std::unexpected(std::format("unable to read map {}", path.string()));
   }

   const auto* map_element = document.FirstChildElement("map");
   if (map_element == nullptr)
   {
      return std::unexpected(std::format("{} is not a tmx map", path.string()));
   }

   const auto width = readUnsignedAttribute(*map_element, "width");
   const auto height = readUnsignedAttribute(*map_element, "height");
   const auto tile_width = readUnsignedAttribute(*map_element, "tilewidth");
   const auto tile_height = readUnsignedAttribute(*map_element, "tileheight");

   if (!width.has_value() || !height.has_value() || !tile_width.has_value() || !tile_height.has_value())
   {
      return std::unexpected(std::format("{} lacks its size or tile size", path.string()));
   }

   TileMapFile map;
   map._size_in_tiles = {*width, *height};
   map._tile_size = {*tile_width, *tile_height};

   const auto map_directory = std::filesystem::absolute(path).parent_path();

   for (const auto* element = map_element->FirstChildElement(); element != nullptr; element = element->NextSiblingElement())
   {
      const std::string_view element_name = element->Name();

      if (element_name == "tileset")
      {
         auto tile_set = readMapTileSet(*element, map_directory);
         if (!tile_set.has_value())
         {
            return std::unexpected(tile_set.error());
         }
         map._tile_sets.push_back(std::move(*tile_set));
      }
      else if (element_name == "layer")
      {
         map._tile_layers.push_back(readTileLayer(*element));
      }
   }

   std::ranges::stable_sort(map._tile_sets, {}, &TileSet::_first_tile_id);
   return map;
}

std::expected<std::vector<std::uint32_t>, std::string> readTileIds(const TileLayer& layer)
{
   if (layer._encoding != "csv")
   {
      return std::unexpected(std::format("layer '{}' uses the unsupported encoding '{}', save it as csv", layer._name, layer._encoding));
   }

   std::vector<std::uint32_t> tile_ids;

   for (const auto entry_range : std::views::split(layer._data, ','))
   {
      const auto entry = trimCsvEntry(std::string_view{entry_range.begin(), entry_range.end()});
      if (entry.empty())
      {
         continue;
      }

      const auto tile_id = parseNumber<std::uint32_t>(entry);
      if (!tile_id.has_value())
      {
         return std::unexpected(std::format("layer '{}' holds the bad tile id '{}'", layer._name, entry));
      }

      tile_ids.push_back(*tile_id);
   }

   return tile_ids;
}
