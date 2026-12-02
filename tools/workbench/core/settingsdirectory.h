#pragma once

#include <filesystem>

/// \brief the directory the workbench keeps its settings in: `%LOCALAPPDATA%\workbench` on windows,
///        `~/Library/Application Support/workbench` on macos and `$XDG_CONFIG_HOME/workbench`,
///        by default `~/.config/workbench`, on linux
[[nodiscard]] std::filesystem::path settingsDirectory();
