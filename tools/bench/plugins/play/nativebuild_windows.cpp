#include "nativebuild.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>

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

/// \brief the cmake visual studio ships, newest version first, or the one on the PATH when there is none
///
/// a cmake on the PATH can be older than the installed visual studio and then finds no generator for it
std::filesystem::path findCmake()
{
   const auto* program_files = std::getenv("ProgramFiles");
   if (program_files == nullptr)
   {
      return "cmake";
   }

   // installations are laid out as <version>/<edition>, e.g. 18/Community. up to 2022 the version
   // directory was named by year, since visual studio 2026 by major version, which makes every
   // short name newer than every year
   struct Candidate
   {
      bool _is_named_by_major_version = false;
      int _version = 0;
      std::filesystem::path _cmake;
   };

   std::vector<Candidate> candidates;
   std::error_code error;
   for (const auto& version : std::filesystem::directory_iterator(std::filesystem::path(program_files) / "Microsoft Visual Studio", error))
   {
      for (const auto& edition : std::filesystem::directory_iterator(version.path(), error))
      {
         const auto cmake = edition.path() / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe";
         const auto version_name = version.path().filename().string();
         const auto version_number = std::atoi(version_name.c_str());
         if ((version_number > 0) && std::filesystem::is_regular_file(cmake, error))
         {
            candidates.push_back({._is_named_by_major_version = (version_name.size() <= 2), ._version = version_number, ._cmake = cmake});
         }
      }
   }

   if (candidates.empty())
   {
      return "cmake";
   }

   const auto newest = std::ranges::max(
      candidates, {}, [](const Candidate& candidate) { return std::pair{candidate._is_named_by_major_version, candidate._version}; }
   );
   return newest._cmake;
}
