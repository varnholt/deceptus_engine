#pragma once

#include "gamesession.h"
#include "plugin.h"

/// \brief gets the native game out of the repository: into the folder it is run from, or into a
///        shipping release
class ReleasePlugin : public Plugin
{
public:
   explicit ReleasePlugin(GameSession& session);

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;
   [[nodiscard]] int runCommandLine(const CommandLine& command_line) override;
   void printUsage() const override;

private:
   void drawDeploySection();
   void drawCopyBackSection();
   void drawPackageSection();
   void drawSteamDeckSection();
   [[nodiscard]] int deployFromCommandLine(const CommandLine& command_line);
   [[nodiscard]] int installOnSteamDeckFromCommandLine(const CommandLine& command_line);

   GameSession& _session;
   bool _is_overwriting_newer = false;    //!< deploys replace the game's newer data files too, e.g. to drop its tuning
   bool _is_running_game_closed = false;  //!< the steam deck install closes a game running on the deck
};
