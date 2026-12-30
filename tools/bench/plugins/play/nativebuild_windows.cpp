#include "nativebuild.h"

#include <array>

#include "executablefile.h"
#include "platformcommands.h"

namespace
{
// linux runs in a docker container whose window wslg shows
constexpr std::array available_platforms{Platform::Windows, Platform::Linux, Platform::WebAssembly, Platform::Switch};

// visual studio is a multi-configuration generator, which puts each configuration into a directory of its own
constexpr auto build_configuration = "Release";
}  // namespace

Platform nativePlatform()
{
   return Platform::Windows;
}

std::span<const Platform> availablePlatforms()
{
   return available_platforms;
}

NativeBuildLayout nativeBuildLayout()
{
   // the release build directory is the one the shipping build has always used on windows
   return {
      ._development_build_directory = "build_windows",
      ._release_build_directory = "build_release",
      ._configure_options = {},
      ._game_in_build_directory = std::filesystem::path(build_configuration) / executableFileName(game_target_name),
   };
}
