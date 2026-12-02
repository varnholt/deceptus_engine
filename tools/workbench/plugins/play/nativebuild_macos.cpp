#include "nativebuild.h"

#include <array>

#include "executablefile.h"
#include "platformcommands.h"

namespace
{
constexpr std::array available_platforms{Platform::MacOS, Platform::WebAssembly, Platform::Switch};
}  // namespace

Platform nativePlatform()
{
   return Platform::MacOS;
}

std::span<const Platform> availablePlatforms()
{
   return available_platforms;
}

NativeBuildLayout nativeBuildLayout()
{
   return {
      ._development_build_directory = "build_macos",
      ._release_build_directory = "build_macos_release",
      ._configure_options = {"-DCMAKE_BUILD_TYPE=Release"},
      ._game_in_build_directory = executableFileName(game_target_name),
   };
}

std::filesystem::path findCmake()
{
   return "cmake";
}
