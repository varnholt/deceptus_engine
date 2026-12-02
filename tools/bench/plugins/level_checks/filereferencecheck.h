#pragma once

#include <filesystem>

#include "levelcheckresult.h"
#include "xmlfile.h"

/// \brief finds files the map refers to that do not exist
///
/// each property resolves the way the engine loads it, sometimes depending on the layer:
/// - `script` under `data/scripts/enemies/` (level.cpp)
/// - `sample`, `sample_open`, `sample_locked` and `filename` under `data/sounds/` (audiobackenddesktop.cpp)
/// - `texture` on the `static_lights` and `lights` layers under `data/light/` (staticlight.cpp)
/// - `texture`, `flowfield_texture`, `normal_map` and `texture_normal` elsewhere relative to the game directory
/// - tileset and image layer sources relative to the map, images inside a tileset relative to the tileset
///
/// \param game_directory the directory holding `data`, which property paths are relative to
[[nodiscard]] LevelCheckResult checkFileReferences(const XmlFile& map_file, const std::filesystem::path& game_directory);
