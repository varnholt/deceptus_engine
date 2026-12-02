#include "ambientocclusionplugin.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

#include "commandline.h"
#include "icons.h"
#include "numberparsing.h"
#include "toolname.h"

namespace
{
constexpr auto maximum_alpha = 255.0f;

enum ExitCode
{
   exit_code_unreadable_input = 2,
   exit_code_unwritable_output = 3,
};

std::optional<AmbientOcclusionSettings> readSettings(const CommandLine& command_line)
{
   AmbientOcclusionSettings settings;

   if (const auto alpha_text = command_line.optionValue("alpha", "a"))
   {
      const auto alpha = parseNumber<float>(*alpha_text);
      if (!alpha.has_value() || (*alpha < 0.0f))
      {
         std::cerr << "[!] bad value for alpha" << std::endl;
         return std::nullopt;
      }

      // truncating, as the qt tool did, keeps --alpha=0.8 producing the same textures as before
      settings._shadow_alpha = static_cast<std::uint8_t>(std::min(*alpha * maximum_alpha, maximum_alpha));
   }

   if (const auto softness_text = command_line.optionValue("softness", "s"))
   {
      const auto softness = parseNumber<float>(*softness_text);
      if (!softness.has_value() || (*softness < 0.0f))
      {
         std::cerr << "[!] bad value for softness" << std::endl;
         return std::nullopt;
      }

      settings._softness = *softness;
   }

   return settings;
}
}  // namespace

std::string_view AmbientOcclusionPlugin::commandName() const
{
   return "generate_ao";
}

std::string_view AmbientOcclusionPlugin::title() const
{
   return "Ambient Occlusion";
}

std::string_view AmbientOcclusionPlugin::category() const
{
   return "art";
}

std::string_view AmbientOcclusionPlugin::description() const
{
   return "Turns a rasterized level layer into the soft shadow texture of the ambient occlusion layer.";
}

char16_t AmbientOcclusionPlugin::icon() const
{
   return Icon::shading;
}

void AmbientOcclusionPlugin::drawUi()
{
   _panel.draw();
}

int AmbientOcclusionPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto settings = readSettings(command_line);
   if (!settings.has_value() || command_line.positionalArguments().empty())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const std::filesystem::path layer_path = command_line.positionalArguments().front();
   std::cout << "[x] processing texture: " << layer_path.string() << std::endl;

   sf::Image layer;
   if (!layer.loadFromFile(layer_path))
   {
      std::cerr << "[!] unable to read file: " << layer_path.string() << std::endl;
      return exit_code_unreadable_input;
   }

   const auto occlusion = generateAmbientOcclusion(layer, *settings);
   const auto output_file_name = ambientOcclusionFileName(layer_path);

   if (!occlusion.saveToFile(output_file_name))
   {
      std::cerr << "[!] unable to write file: " << output_file_name << std::endl;
      return exit_code_unwritable_output;
   }

   std::cout << "[x] written ao texture to: " << output_file_name << std::endl;
   return exit_code_success;
}

void AmbientOcclusionPlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " generate_ao [options] <layer.png>\n"
                "\n"
                "writes <layer>_ao.png into the current directory\n"
                "\n"
                "options:\n"
                "  -a, --alpha <0..1>      shadow opacity before blurring (default 0.5)\n"
                "  -s, --softness <px>     blur standard deviation in pixels (default 4.75)\n";
}
