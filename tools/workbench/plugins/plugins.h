#pragma once

#include <memory>
#include <vector>

#include "workbenchplugin.h"

/// \brief every plugin the workbench offers, in navigation order
[[nodiscard]] std::vector<std::unique_ptr<WorkbenchPlugin>> createPlugins();
