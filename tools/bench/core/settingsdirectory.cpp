#include "settingsdirectory.h"

#include <cstdlib>

namespace
{
constexpr auto settings_folder_name = "workbench";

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
   return applicationSettingsBase() / settings_folder_name;
}
