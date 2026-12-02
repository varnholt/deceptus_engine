#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using PatchLog = std::function<void(const std::string& line)>;

/// \brief the level directory artists' patches are meant for, `data/level-catacombs`
///
/// looked for below the current directory and up to twelve of its parents, so the workbench
/// finds it when started from the game directory as well as from tools/workbench
[[nodiscard]] std::optional<std::filesystem::path> findLevelDirectory();

/// \brief the `.diff` and `.patch` files directly inside a directory, sorted by name
[[nodiscard]] std::vector<std::filesystem::path> findPatchFiles(const std::filesystem::path& directory);

/// \brief applies every file patch of a unified diff to the files in the target directory
///
/// each hunk's outcome is logged. when no hunk failed the patch file is moved into an
/// `applied_patches` directory next to it, so it is not offered a second time.
/// \return true when no hunk failed
[[nodiscard]] bool
applyPatchFile(const std::filesystem::path& patch_path, const std::filesystem::path& target_directory, const PatchLog& log);
