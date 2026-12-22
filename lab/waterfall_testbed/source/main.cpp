#include "commandline.h"
#include "framesequence.h"
#include "numberparsing.h"
#include "roomscene.h"
#include "testbedwindow.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace
{
constexpr auto default_level_path = "data/level-catacombs/catacombs.tmx";

template <typename Number>
void readNumberOption(const CommandLine& command_line, std::string_view name, Number& number)
{
   const auto value = command_line.optionValue(name, name);
   if (value.has_value())
   {
      number = parseNumber<Number>(value.value()).value_or(number);
   }
}

FrameSequenceSettings readFrameSequenceSettings(const CommandLine& command_line, const std::filesystem::path& output_directory)
{
   FrameSequenceSettings settings;
   settings._output_directory = output_directory;
   settings._waterfall_id = command_line.optionValue("waterfall", "w").value_or(std::string{});
   for (const auto& path : command_line.positionalArguments())
   {
      settings._shader_paths.emplace_back(path);
   }
   settings._top_animation_shown = command_line.optionValue("gradient", "g").value_or("on") != "off";
   readNumberOption(command_line, "width", settings._area_size.x);
   readNumberOption(command_line, "height", settings._area_size.y);
   readNumberOption(command_line, "zoom", settings._zoom);
   readNumberOption(command_line, "frames", settings._frame_count);
   readNumberOption(command_line, "fps", settings._frames_per_second);
   readNumberOption(command_line, "time", settings._start_time_s);
   return settings;
}

/// \brief a packed testbed brings its artwork along next to the executable, otherwise the repository has it
std::filesystem::path findRootDirectory(const std::filesystem::path& executable_path)
{
   const auto executable_directory = std::filesystem::absolute(executable_path).parent_path();
   return std::filesystem::exists(executable_directory / default_level_path) ? executable_directory
                                                                             : std::filesystem::path{REPOSITORY_DIRECTORY};
}
}  // namespace

int main(int argument_count, char* arguments[])
{
   const CommandLine command_line(argument_count, arguments, 1);

   // a relative output directory belongs to the caller's directory, everything else to the repository
   const auto output_option = command_line.optionValue("output", "o");
   const auto output_directory = output_option.has_value() ? std::filesystem::absolute(output_option.value()) : std::filesystem::path{};
   std::filesystem::current_path(findRootDirectory(arguments[0]));

   const auto scene = RoomScene::load(default_level_path);
   if (!scene.has_value())
   {
      std::cerr << scene.error() << '\n';
      return EXIT_FAILURE;
   }

   if (!output_option.has_value())
   {
      return runTestbedWindow(scene.value()) ? EXIT_SUCCESS : EXIT_FAILURE;
   }

   const auto settings = readFrameSequenceSettings(command_line, output_directory);
   if (settings._shader_paths.empty())
   {
      std::cerr << "name at least one fragment shader to render\n";
      return EXIT_FAILURE;
   }

   const auto written = writeFrameSequence(scene.value(), settings);
   if (!written.has_value())
   {
      std::cerr << written.error() << '\n';
      return EXIT_FAILURE;
   }

   return EXIT_SUCCESS;
}
