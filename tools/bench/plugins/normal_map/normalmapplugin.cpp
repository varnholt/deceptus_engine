#include "normalmapplugin.h"

#include <filesystem>
#include <iostream>
#include <optional>
#include <string>

#include "commandline.h"
#include "icons.h"
#include "normalmapgenerator.h"
#include "numberparsing.h"
#include "toolname.h"

namespace
{
enum ExitCode
{
   exit_code_unreadable_input = 2,
   exit_code_unwritable_output = 3,
};

constexpr auto default_suffix = "_normals";

/// \brief reads an optional number argument into `target`
/// \return false when the argument is given but is not a number
template <typename Number>
bool readNumberOption(const CommandLine& command_line, std::string_view long_name, std::string_view short_name, Number& target)
{
   const auto text = command_line.optionValue(long_name, short_name);
   if (!text.has_value())
   {
      return !command_line.hasOption(long_name, short_name);
   }

   const auto number = parseNumber<Number>(*text);
   if (!number.has_value())
   {
      return false;
   }

   target = *number;
   return true;
}

std::optional<NormalMapSettings> readSettings(const CommandLine& command_line)
{
   NormalMapSettings settings;

   if (!readNumberOption(command_line, "tile-size", "t", settings._tile_size) || (settings._tile_size == 0))
   {
      std::cerr << "[!] bad value for tile size" << std::endl;
      return std::nullopt;
   }

   if (!readNumberOption(command_line, "detail-gain", "d", settings._detail_gain))
   {
      std::cerr << "[!] bad value for detail gain" << std::endl;
      return std::nullopt;
   }

   if (!readNumberOption(command_line, "bevel-gain", "b", settings._bevel_gain))
   {
      std::cerr << "[!] bad value for bevel gain" << std::endl;
      return std::nullopt;
   }

   return settings;
}
}  // namespace

std::string_view NormalMapPlugin::commandName() const
{
   return "generate_normals";
}

std::string_view NormalMapPlugin::title() const
{
   return "Normal Maps";
}

std::string_view NormalMapPlugin::category() const
{
   return "art";
}

std::string_view NormalMapPlugin::description() const
{
   return "Generates tangent space normal maps for tile atlases, keeping every filter inside its tile.";
}

char16_t NormalMapPlugin::icon() const
{
   return Icon::lighting;
}

void NormalMapPlugin::drawUi()
{
   _panel.draw();
}

int NormalMapPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto settings = readSettings(command_line);
   const auto& diffuse_paths = command_line.positionalArguments();
   if (!settings.has_value() || diffuse_paths.empty())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const auto output_directory = command_line.optionValue("output-dir", "o");
   const auto suffix = command_line.optionValue("suffix", "s").value_or(default_suffix);

   for (const std::filesystem::path diffuse_path : diffuse_paths)
   {
      sf::Image diffuse;
      if (!diffuse.loadFromFile(diffuse_path))
      {
         std::cerr << "[!] unable to read file: " << diffuse_path.string() << std::endl;
         return exit_code_unreadable_input;
      }

      const auto normal_map = generateNormalMap(diffuse, *settings);
      if (!normal_map.has_value())
      {
         std::cerr << "[!] " << diffuse_path.string() << ": " << normal_map.error() << std::endl;
         return exit_code_unreadable_input;
      }

      const auto target_directory = output_directory.has_value() ? std::filesystem::path{*output_directory} : diffuse_path.parent_path();
      const auto output_path = normalMapPath(diffuse_path, target_directory, suffix);
      if (!normal_map->saveToFile(output_path))
      {
         std::cerr << "[!] unable to write file: " << output_path.string() << std::endl;
         return exit_code_unwritable_output;
      }

      std::cout << diffuse_path.string() << " -> " << output_path.string() << std::endl;
   }

   return exit_code_success;
}

void NormalMapPlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " generate_normals [options] <atlas.png> [<atlas.png> ...]\n"
                "\n"
                "writes a tangent space normal map <atlas>_normals.png next to each tile atlas;\n"
                "every filter stays inside its tile so detail never bleeds into the next one\n"
                "\n"
                "options:\n"
                "  -t, --tile-size <px>       edge length of the atlas' square tiles (default 24)\n"
                "  -d, --detail-gain <gain>   strength of the relief taken from the luminance (default 7)\n"
                "  -b, --bevel-gain <gain>    strength of the dome rounding off silhouettes (default 280)\n"
                "  -o, --output-dir <dir>     directory for the normal maps (default: next to each atlas)\n"
                "  -s, --suffix <text>        appended to the atlas name (default _normals)\n";
}
