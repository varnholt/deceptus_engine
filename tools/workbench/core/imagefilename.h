#pragma once

#include <filesystem>
#include <string>

/// \brief the file name up to its first dot, so `level.v2.png` gives `level`
///
/// the tools name their outputs after this, and the level batch files rely on those names
[[nodiscard]] std::string fileBaseName(const std::filesystem::path& path);

/// \brief the file name after its last dot, without the dot
[[nodiscard]] std::string fileSuffix(const std::filesystem::path& path);
