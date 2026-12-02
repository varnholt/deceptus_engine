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

private:
   void drawDeploySection();
   void drawPackageSection();

   GameSession& _session;
};
