#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "platformcommands.h"

/// \brief how the tool logs in to a steam deck over ssh
struct SteamDeckLogin
{
   std::string _host;      //!< the deck's network name or address
   std::string _user;      //!< "deck" unless it was changed on the deck
   std::string _password;  //!< the user's password, empty to log in with an ssh key
};

/// \brief the command that installs the latest linux build on a steam deck and adds it to steam's library
///
/// it runs the system's ssh, which windows, linux and macos ship, so no ssh library is linked. the
/// deck downloads the build from the latest release itself and installs it in ~/Games, keeping the
/// installed game when the new one would not start there, then adds the game to steam with its
/// artwork (steamdeckinstall.sh and steamshortcut.py, which run on the deck). a password reaches ssh
/// through this tool, which ssh runs as its askpass program (see requestedSshPassword()).
/// \param is_running_game_closed whether a game running on the deck is closed; otherwise the install stops
[[nodiscard]] PlatformCommand steamDeckInstallCommand(const SteamDeckLogin& login, bool is_running_game_closed);

/// \brief why the install ended with an exit code, for the codes the deck's script uses
[[nodiscard]] std::optional<std::string> describeSteamDeckExitCode(std::uint32_t exit_code);

/// \brief the password to answer ssh's prompt with, when ssh started this tool as its askpass program
///
/// ssh then runs the tool with the prompt as its only argument and reads the password from its output
[[nodiscard]] std::optional<std::string> requestedSshPassword();
