#pragma once

#include "cutsceneeditorpanel.h"
#include "workbenchplugin.h"

/// \brief edits the cutscene json files that data/scripts/cutscene.lua plays, see data/scripts/cutscene.md
class CutsceneEditorPlugin : public WorkbenchPlugin
{
public:
   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;

private:
   CutsceneEditorPanel _panel;  //!< the editor shown in the plugin's tab
};
