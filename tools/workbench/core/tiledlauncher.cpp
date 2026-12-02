#include "tiledlauncher.h"

#include <array>
#include <cstdlib>
#include <format>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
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

#ifdef _WIN32
/// \brief one argument of a windows command line, quoted so a path with spaces stays one argument
std::wstring quotedArgument(const std::filesystem::path& path)
{
   return L"\"" + path.wstring() + L"\"";
}
#endif
}  // namespace

std::optional<std::filesystem::path> findInstalledTiled()
{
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

   return std::nullopt;
}

std::expected<void, std::string> openInTiled(const std::filesystem::path& tiled_executable, const std::filesystem::path& map_file)
{
#ifdef _WIN32
   // tiled starts in the map's folder, where a relative path would no longer lead to the map
   const auto absolute_map_file = std::filesystem::absolute(map_file);
   auto command_line = quotedArgument(tiled_executable) + L" " + quotedArgument(absolute_map_file);

   STARTUPINFOW startup_info{};
   startup_info.cb = sizeof(startup_info);
   PROCESS_INFORMATION process_information{};

   // no handles are inherited and nothing waits for it: tiled belongs to the user, not to the workbench
   if (
      CreateProcessW(
         tiled_executable.c_str(),
         command_line.data(),
         nullptr,
         nullptr,
         FALSE,
         CREATE_NEW_PROCESS_GROUP,
         nullptr,
         absolute_map_file.parent_path().c_str(),
         &startup_info,
         &process_information
      ) == 0
   )
   {
      return std::unexpected(std::format("Could not start {}: error {}", tiled_executable.string(), GetLastError()));
   }

   CloseHandle(process_information.hThread);
   CloseHandle(process_information.hProcess);
   return {};
#else
   static_cast<void>(tiled_executable);
   static_cast<void>(map_file);
   return std::unexpected(std::string{"Opening Tiled is only supported on Windows."});
#endif
}
