#include "appearance.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef _WIN32
#include <dwmapi.h>
#include <windows.h>
#endif

namespace
{
constexpr auto light_name = "light";
constexpr auto dark_name = "dark";
constexpr auto system_name = "system";

std::filesystem::path settingsFilePath()
{
   const auto* local_application_data = std::getenv("LOCALAPPDATA");
   const auto* home = std::getenv("HOME");
   const std::filesystem::path base = (local_application_data != nullptr) ? local_application_data : ((home != nullptr) ? home : ".");
   return base / "workbench" / "appearance.txt";
}
}  // namespace

bool isSystemInDarkMode()
{
#ifdef _WIN32
   // windows stores the app colour choice as AppsUseLightTheme: 0 for dark, 1 for light
   DWORD uses_light_theme = 1;
   DWORD value_size = sizeof(uses_light_theme);
   const auto result = RegGetValueW(
      HKEY_CURRENT_USER,
      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
      L"AppsUseLightTheme",
      RRF_RT_REG_DWORD,
      nullptr,
      &uses_light_theme,
      &value_size
   );

   return (result != ERROR_SUCCESS) || (uses_light_theme == 0);
#else
   return true;
#endif
}

Appearance loadAppearance()
{
   std::ifstream settings_file(settingsFilePath());
   std::string name;
   settings_file >> name;

   if (name == light_name)
   {
      return Appearance::Light;
   }

   if (name == dark_name)
   {
      return Appearance::Dark;
   }

   return Appearance::System;
}

void saveAppearance(Appearance appearance)
{
   const auto path = settingsFilePath();

   // a setting that cannot be stored only means the next start uses the default again
   std::error_code ignored_error;
   std::filesystem::create_directories(path.parent_path(), ignored_error);

   std::ofstream settings_file(path);
   switch (appearance)
   {
      case Appearance::Light:
      {
         settings_file << light_name;
         break;
      }
      case Appearance::Dark:
      {
         settings_file << dark_name;
         break;
      }
      case Appearance::System:
      {
         settings_file << system_name;
         break;
      }
   }
}

void setTitleBarDark(sf::WindowHandle window_handle, bool dark)
{
#ifdef _WIN32
   // DWMWA_USE_IMMERSIVE_DARK_MODE, named in the sdk only from windows 11 on
   constexpr DWORD immersive_dark_mode_attribute = 20;
   const BOOL use_dark = dark ? TRUE : FALSE;
   DwmSetWindowAttribute(window_handle, immersive_dark_mode_attribute, &use_dark, sizeof(use_dark));
#else
   static_cast<void>(window_handle);
   static_cast<void>(dark);
#endif
}
