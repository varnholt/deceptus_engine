#pragma once

#include <filesystem>

#include "levelcheckresult.h"
#include "xmlfile.h"

/// \brief finds object properties that nothing reads, such as a mistyped name
///
/// the engine ignores a property it does not know, so the object silently keeps the default. a name
/// counts as read when it is quoted somewhere in the engine's sources, or when the object's enemy
/// script or a script that one requires mentions it. numbered names such as `01_text_color` or
/// `animation_main_0` are looked up without their number.
///
/// \param game_directory the directory holding `data`, where the enemy scripts are
[[nodiscard]] LevelCheckResult checkPropertyNames(const XmlFile& map_file, const std::filesystem::path& game_directory);
