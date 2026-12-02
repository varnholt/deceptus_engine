#include "eyepositionsplugin.h"

#include <algorithm>
#include <iostream>
#include <ranges>

#include "commandline.h"
#include "icons.h"
#include "toolname.h"

namespace
{
enum ExitCode
{
   exit_code_unreadable_input = 2,
   exit_code_unwritable_output = 3,
};

void reportDetectionGaps(const EyeDetectionResult& detection)
{
   for (const auto& [cycle_name, detected_frames] : detection._detected_frames)
   {
      // cycles built by reversal repeat their source, which is reported already
      if (reversedCycleSource(cycle_name).has_value())
      {
         continue;
      }

      const auto detected_count = std::ranges::count(detected_frames, true);
      if (detected_count < static_cast<std::ptrdiff_t>(detected_frames.size()))
      {
         std::cout << cycle_name << ": " << detected_count << "/" << detected_frames.size() << " frames detected, rest interpolated\n";
      }
   }

   const auto undetected_cycles =
      detection._undetected_cycles.empty()
         ? std::string{"none"}
         : (detection._undetected_cycles | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
   std::cout << "\nno eye found in any frame: " << undetected_cycles << "\n";
}
}  // namespace

std::string_view EyePositionsPlugin::commandName() const
{
   return "eye_positions";
}

std::string_view EyePositionsPlugin::title() const
{
   return "Eye Positions";
}

std::string_view EyePositionsPlugin::category() const
{
   return "art";
}

std::string_view EyePositionsPlugin::description() const
{
   return "Finds the player's eye in every frame, which places the head torch, and shows it frame by frame.";
}

char16_t EyePositionsPlugin::icon() const
{
   return Icon::eye;
}

void EyePositionsPlugin::drawUi()
{
   _panel.draw();
}

int EyePositionsPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto paths = spriteDataPaths(command_line.optionValue("sprites", "s")
                                         .transform([](const std::string& text) { return std::filesystem::path{text}; })
                                         .value_or(defaultSpritesDirectory()));

   sf::Image sprite_sheet;
   if (!sprite_sheet.loadFromFile(paths._texture))
   {
      std::cerr << "[!] unable to read file: " << paths._texture.string() << std::endl;
      return exit_code_unreadable_input;
   }

   const auto cycles = readAnimationCycles(paths._animations);
   if (!cycles.has_value())
   {
      std::cerr << "[!] " << cycles.error() << std::endl;
      return exit_code_unreadable_input;
   }

   const auto detection = detectEyePositions(sprite_sheet, *cycles);
   reportDetectionGaps(detection);

   const auto output_path = command_line.optionValue("out", "o");
   if (!output_path.has_value() && !command_line.hasOption("write", "w"))
   {
      std::cout << detection._positions.size() << " cycles detected (dry run, nothing written)" << std::endl;
      return exit_code_success;
   }

   const std::filesystem::path written_path = output_path.value_or(paths._eye_positions.string());
   if (!writeEyePositions(written_path, detection._positions))
   {
      std::cerr << "[!] unable to write file: " << written_path.string() << std::endl;
      return exit_code_unwritable_output;
   }

   std::cout << "wrote " << detection._positions.size() << " cycles to " << written_path.string() << std::endl;
   return exit_code_success;
}

void EyePositionsPlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " eye_positions [options]\n"
                "\n"
                "finds the player's eye in every frame of player.png, the point the head torch is placed from;\n"
                "without --write or --out it only reports how many frames had to be interpolated\n"
                "\n"
                "options:\n"
                "  -s, --sprites <dir>     directory holding player.png, animations.json and eye_positions.json\n"
                "                          (default: data/sprites, searched from here upwards)\n"
                "  -w, --write             writes eye_positions.json into that directory\n"
                "  -o, --out <file>        writes the result to this file instead\n";
}
