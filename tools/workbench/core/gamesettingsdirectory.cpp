#include "gamesettingsdirectory.h"

#include <cstdlib>
#include <string>

namespace
{

constexpr auto* development_folder_name = "deceptus-dev";
constexpr auto* release_folder_name = "deceptus";
constexpr auto* settings_folder_name = "settings";

std::optional<std::filesystem::path> environmentPath(const char* name)
{
   const auto* value = std::getenv(name);
   if ((value == nullptr) || (*value == '\0'))
   {
      return std::nullopt;
   }
   return std::filesystem::path{value};
}

}  // namespace

std::optional<std::filesystem::path> gameDataDirectory(
   GameBuild build,
   const std::optional<std::filesystem::path>& application_data,
   const std::optional<std::filesystem::path>& user_profile
)
{
   const std::string folder_name = (build == GameBuild::Development) ? development_folder_name : release_folder_name;
   if (application_data.has_value())
   {
      return *application_data / folder_name;
   }

   // the game falls back to a hidden folder in the profile, as on unix
   if (user_profile.has_value())
   {
      return *user_profile / ("." + folder_name);
   }
   return std::nullopt;
}

std::optional<std::filesystem::path> gameSettingsDirectory(GameBuild build)
{
   const auto data_directory = gameDataDirectory(build, environmentPath("APPDATA"), environmentPath("USERPROFILE"));
   if (!data_directory.has_value())
   {
      return std::nullopt;
   }
   return *data_directory / settings_folder_name;
}
