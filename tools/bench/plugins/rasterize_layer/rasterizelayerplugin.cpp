#include "rasterizelayerplugin.h"

#include <algorithm>
#include <filesystem>
#include <iostream>

#include "commandline.h"
#include "icons.h"
#include "layerrasterizer.h"
#include "tilemapfile.h"
#include "toolname.h"

namespace
{
enum ExitCode
{
   exit_code_unreadable_input = 2,
   exit_code_unwritable_output = 3,
};

constexpr auto positional_argument_count = 2;
}  // namespace

std::string_view RasterizeLayerPlugin::commandName() const
{
   return "rasterize_layer";
}

std::string_view RasterizeLayerPlugin::title() const
{
   return "Rasterize Layer";
}

std::string_view RasterizeLayerPlugin::category() const
{
   return "art";
}

std::string_view RasterizeLayerPlugin::description() const
{
   return "Draws one tile layer of a map into a png of exactly the map's size, the input of the ambient occlusion tool.";
}

char16_t RasterizeLayerPlugin::icon() const
{
   return Icon::layers;
}

void RasterizeLayerPlugin::drawUi()
{
   _panel.draw();
}

int RasterizeLayerPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto layer_name = command_line.optionValue("show-layer", "l");
   const auto& positional_arguments = command_line.positionalArguments();
   if (!layer_name.has_value() || (positional_arguments.size() != positional_argument_count))
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const std::filesystem::path map_path = positional_arguments[0];
   const std::filesystem::path output_path = positional_arguments[1];

   const auto map = loadTileMapFile(map_path);
   if (!map.has_value())
   {
      std::cerr << "[!] " << map.error() << std::endl;
      return exit_code_unreadable_input;
   }

   std::cout << "[x] map is " << map->_size_in_tiles.x << "x" << map->_size_in_tiles.y << " tiles at " << map->_tile_size.x << "x"
             << map->_tile_size.y << "px" << std::endl;
   std::cout << "[x] loaded " << map->_tile_sets.size() << " tilesets" << std::endl;

   const auto layer = std::ranges::find(map->_tile_layers, *layer_name, &TileLayer::_name);
   if (layer == map->_tile_layers.end())
   {
      std::cerr << "[!] no tile layer named '" << *layer_name << "' in map" << std::endl;
      return exit_code_unreadable_input;
   }

   if (layer->_has_pixel_offset)
   {
      std::cout << "[!] layer '" << *layer_name << "' has a pixel offset which is not applied" << std::endl;
   }

   const auto rasterized = rasterizeLayer(*map, *layer);
   if (!rasterized.has_value())
   {
      std::cerr << "[!] " << rasterized.error() << std::endl;
      return exit_code_unreadable_input;
   }

   const auto image_size = rasterized->_image.getSize();
   std::cout << "[x] drew " << rasterized->_drawn_tile_count << " tiles (" << rasterized->_unique_tile_count << " unique)" << std::endl;
   std::cout << "[x] writing " << image_size.x << "x" << image_size.y << " texture to " << output_path.string() << std::endl;

   if (!rasterized->_image.saveToFile(output_path))
   {
      std::cerr << "[!] unable to write file: " << output_path.string() << std::endl;
      return exit_code_unwritable_output;
   }

   return exit_code_success;
}

void RasterizeLayerPlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " rasterize_layer --show-layer <name> <map.tmx> <output.png>\n"
                "\n"
                "draws one tile layer of a tmx map into a png of exactly map width x map height tiles,\n"
                "with the map origin at 0, 0; layer pixel offsets are not applied\n"
                "\n"
                "options:\n"
                "  -l, --show-layer <name>   name of the tile layer to draw\n";
}
