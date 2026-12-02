#pragma once

#include <memory>
#include <vector>

#include "outputlog.h"
#include "play/gamesession.h"
#include "plugin.h"

/// \brief what the tool shares between its pages: the game they build and start, and the
///        output they write to
struct PluginServices
{
   GameSession& _game_session;
   OutputLog& _output;
};

/// \brief every plugin the tool offers, in navigation order
[[nodiscard]] std::vector<std::unique_ptr<Plugin>> createPlugins(const PluginServices& services);
