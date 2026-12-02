#pragma once

#include "gamesession.h"
#include "workbenchplugin.h"

/// \brief gets the windows game out of the repository: into the folder it is run from, or into a
///        shipping release
class ReleasePlugin : public WorkbenchPlugin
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
   [[nodiscard]] int deployFromCommandLine(const CommandLine& command_line);

   GameSession& _session;
   bool _is_overwriting_newer = false;  //!< deploys replace the game's newer data files too, e.g. to drop its tuning
};
