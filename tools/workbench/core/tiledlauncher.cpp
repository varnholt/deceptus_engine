#include "tiledlauncher.h"

#include <array>
#include <cstdlib>

#include "detachedprocess.h"
#include "executablefile.h"

namespace
{
#ifdef _WIN32
constexpr auto tiled_executable_name = "Tiled.exe";

/// \brief where an installer puts Tiled below a folder an environment variable names
struct InstallLocation
{
   const char* _environment_variable;
   const char* _subdirectory;
};

constexpr std::array install_locations{
   InstallLocation{"ProgramFiles", "Tiled"},
   InstallLocation{"LOCALAPPDATA", "Programs/Tiled"},
};
#else
// the name linux packages and the appimage install it under
constexpr auto tiled_executable_name = "tiled";
#endif

#ifdef __APPLE__
// the application bundle a mac user drags into the applications folder
constexpr auto tiled_application_bundle_executable = "/Applications/Tiled.app/Contents/MacOS/Tiled";
#endif
}  // namespace

std::optional<std::filesystem::path> findInstalledTiled()
{
#ifdef _WIN32
   for (const auto& location : install_locations)
   {
      const auto* base_directory = std::getenv(location._environment_variable);
      if (base_directory == nullptr)
      {
         continue;
      }

      const auto executable = std::filesystem::path(base_directory) / location._subdirectory / tiled_executable_name;
      std::error_code error;
      if (std::filesystem::is_regular_file(executable, error))
      {
         return executable;
      }
   }
#else
   if (const auto executable = findExecutable(tiled_executable_name); executable.has_value())
   {
      return *executable;
   }
#endif

#ifdef __APPLE__
   std::error_code error;
   if (std::filesystem::is_regular_file(tiled_application_bundle_executable, error))
   {
      return tiled_application_bundle_executable;
   }
#endif

   return std::nullopt;
}

std::expected<void, std::string> openInTiled(const std::filesystem::path& tiled_executable, const std::filesystem::path& map_file)
{
   // tiled starts in the map's folder, where a relative path would no longer lead to the map
   const auto absolute_map_file = std::filesystem::absolute(map_file);
   const auto utf8_map_file = absolute_map_file.u8string();

   // tiled belongs to the user, not to the workbench, and keeps running when the workbench is closed
   return startDetachedProcess(
      tiled_executable, {std::string(utf8_map_file.begin(), utf8_map_file.end())}, absolute_map_file.parent_path()
   );
}
