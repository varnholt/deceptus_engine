#pragma once

#include <memory>
#include <vector>

#include "outputlog.h"
#include "play/gamesession.h"
#include "workbenchplugin.h"

/// \brief what the workbench shares between its pages: the game they build and start, and the
///        output they write to
struct WorkbenchServices
{
   GameSession& _game_session;
   OutputLog& _output;
};

/// \brief every plugin the workbench offers, in navigation order
[[nodiscard]] std::vector<std::unique_ptr<WorkbenchPlugin>> createPlugins(const WorkbenchServices& services);
