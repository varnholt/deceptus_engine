#pragma once

#include "gamesession.h"

/// \brief what the user asked for in the toolbar besides running the game
struct ToolbarRequest
{
   bool _is_output_requested = false;  //!< the status was clicked, so the output should open
};

/// \brief the bar above every page: platform, level and checkpoint, and play, stop and build
///
/// it is always there, so the game can be started from whatever page is open, e.g. right after
/// changing a sprite in the animation editor
[[nodiscard]] ToolbarRequest drawGameToolbar(GameSession& session);

/// \brief F5 starts the selected platform, Shift+F5 stops what runs, Ctrl+B builds the selected platform
void handleGameShortcuts(GameSession& session);
