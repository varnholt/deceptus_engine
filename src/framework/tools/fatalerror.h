#pragma once

#include <string>

///
/// \brief Tells the player why the game cannot start.
///
/// Writes the message to the log and to stderr. On Windows it also shows a message box, because a
/// game started by double-click has no console where stderr could be read.
///
/// \param message what went wrong and what the player can do about it.
///
void showFatalError(const std::string& message);
