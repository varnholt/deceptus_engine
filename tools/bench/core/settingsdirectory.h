#pragma once

#include <filesystem>

/// \brief the directory the tool keeps its settings in, a folder named like the tool: below
///        `%LOCALAPPDATA%` on windows, `~/Library/Application Support` on macos and
///        `$XDG_CONFIG_HOME`, by default `~/.config`, on linux
[[nodiscard]] std::filesystem::path settingsDirectory();

/// \brief copies the settings of the tool's previous name into the settings directory, once
///
/// runs before anything reads a setting; does nothing when the settings directory exists already
/// or there are no previous settings. when the copy fails the partial copy is removed, so the
/// tool starts with its defaults and the next start tries again.
void adoptPreviousSettings();
