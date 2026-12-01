#pragma once

#include <filesystem>

/// \brief the directory the workbench keeps its settings in, under the user's local application data
[[nodiscard]] std::filesystem::path settingsDirectory();
