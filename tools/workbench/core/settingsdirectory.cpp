#include "settingsdirectory.h"

#include <cstdlib>

std::filesystem::path settingsDirectory()
{
   const auto* local_application_data = std::getenv("LOCALAPPDATA");
   const auto* home = std::getenv("HOME");
   const std::filesystem::path base = (local_application_data != nullptr) ? local_application_data : ((home != nullptr) ? home : ".");
   return base / "workbench";
}
