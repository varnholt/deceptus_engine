#pragma once

#include <filesystem>

#include "levelcheckresult.h"
#include "xmlfile.h"

/// \brief finds the object names a level script uses that the map does not contain
///
/// the engine resolves mechanisms by their tmx object name, so a rename in tiled fails silently:
/// `setMechanismEnabled` still runs, finds nothing, and the mechanism never reacts. the script is
/// scanned as text, comments left out, for the calls that name an object:
/// - `setMechanismEnabled("name", bool, "layer")` and `setMechanismVisible(...)`: the object has
///   to be in that layer; the layer `imagelayers` names an image layer instead
/// - `showDialogue("name")`: the object has to be in the `dialogues` layer
/// - `object_id == "name"`, how scripts dispatch events: the object can be in any layer
[[nodiscard]] LevelCheckResult checkScriptReferences(const XmlFile& map_file, const std::filesystem::path& script_path);
