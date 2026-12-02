#pragma once

#include <string>

#include "gamesession.h"
#include "workbenchplugin.h"

/// \brief how the game is started from the workbench: its window and splash screen, and every platform
///
/// the platform, level and checkpoint are chosen in the toolbar, which starts the selected platform;
/// this page builds and starts any of them. the choices reach the windows and linux game as its
/// launch configuration, a json file named by an environment variable that is set for the game
/// process only, so the player's own settings stay untouched
class PlayPlugin : public WorkbenchPlugin
{
public:
   explicit PlayPlugin(GameSession& session);

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;

private:
   void drawPlatformSection();
   void drawLevelSection();
   void drawWindowSection();

   GameSession& _session;
};
