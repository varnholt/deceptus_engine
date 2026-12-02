#pragma once

#include <string>

#include "gamesession.h"
#include "workbenchplugin.h"

/// \brief the paths the workbench needs once and then keeps: the repository, the windows game, the
///        deploy folder and the switch emulator
///
/// opened from the gear next to the appearance switch rather than listed among the pages
class SettingsPlugin : public WorkbenchPlugin
{
public:
   explicit SettingsPlugin(GameSession& session);

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   [[nodiscard]] bool isListedInNavigation() const override;
   void drawUi() override;

private:
   void drawRepositorySection();
   void drawGameSection();
   void drawSwitchSection();
   void drawTiledSection();

   GameSession& _session;
   std::string _repository_text;           //!< the repository directory as typed or picked
   std::string _deploy_directory_text;     //!< the deploy folder as typed or picked
   std::string _emulator_executable_text;  //!< the emulator executable as typed or picked
   std::string _tiled_executable_text;     //!< the map editor as typed or picked, empty for the installed one
};
