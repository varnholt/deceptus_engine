#include "settingsdirectory.h"

#include <cstdlib>

#include "toolname.h"

namespace
{
// the tool was called "workbench" before; its settings stay in a folder of that name until the
// first start under the new name copies them over
constexpr auto previous_settings_folder_name = "workbench";

std::filesystem::path environmentPath(const char* name, const std::filesystem::path& fallback)
{
   const auto* value = std::getenv(name);
   return ((value != nullptr) && (*value != '\0')) ? std::filesystem::path(value) : fallback;
}

/// \brief the folder the system keeps applications' per-user settings in
std::filesystem::path applicationSettingsBase()
{
#ifdef _WIN32
   return environmentPath("LOCALAPPDATA", environmentPath("USERPROFILE", "."));
#elif defined(__APPLE__)
   return environmentPath("HOME", ".") / "Library" / "Application Support";
#else
   // the xdg base directory specification
   return environmentPath("XDG_CONFIG_HOME", environmentPath("HOME", ".") / ".config");
#endif
}
}  // namespace

std::filesystem::path settingsDirectory()
{
   return applicationSettingsBase() / tool_name;
}

void adoptPreviousSettings()
{
   const auto settings_directory = settingsDirectory();
   const auto previous_settings_directory = applicationSettingsBase() / previous_settings_folder_name;

   std::error_code error;
   if (std::filesystem::exists(settings_directory, error) || !std::filesystem::is_directory(previous_settings_directory, error))
   {
      return;
   }

   std::filesystem::copy(previous_settings_directory, settings_directory, std::filesystem::copy_options::recursive, error);
   if (error)
   {
      std::filesystem::remove_all(settings_directory, error);
   }
}
