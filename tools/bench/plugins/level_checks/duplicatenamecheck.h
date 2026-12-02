#pragma once

#include "levelcheckresult.h"
#include "xmlfile.h"

/// \brief finds object names used by more than one object of a map
///
/// the engine uses an object's name as its identifier, so two objects sharing a name are
/// ambiguous and the script or a link silently targets the wrong one. unnamed objects, such as
/// moving platform nodes, are not identifiers and are left out.
[[nodiscard]] LevelCheckResult checkDuplicateObjectNames(const XmlFile& map_file);
