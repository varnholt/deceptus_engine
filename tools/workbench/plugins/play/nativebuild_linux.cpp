#include "nativebuild.h"

#include <array>

#include "executablefile.h"
#include "platformcommands.h"

namespace
{
// docker can still build linux on a linux host, but it gains nothing there, so the game builds natively
constexpr std::array available_platforms{Platform::Linux, Platform::WebAssembly, Platform::Switch};
}  // namespace

Platform nativePlatform()
{
   return Platform::Linux;
}

std::span<const Platform> availablePlatforms()
{
   return available_platforms;
}

NativeBuildLayout nativeBuildLayout()
{
   // build_linux is the docker build's, which windows still uses; its cmake cache holds the container's paths
   return {
      ._development_build_directory = "build_linux_native",
      ._release_build_directory = "build_linux_release",
      ._configure_options = {"-DCMAKE_BUILD_TYPE=Release"},
      ._game_in_build_directory = executableFileName(game_target_name),
   };
}

std::filesystem::path findCmake()
{
   return "cmake";
}
