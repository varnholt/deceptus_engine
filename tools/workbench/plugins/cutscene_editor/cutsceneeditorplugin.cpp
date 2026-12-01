#include "cutsceneeditorplugin.h"

std::string_view CutsceneEditorPlugin::commandName() const
{
   return "cutscene_editor";
}

std::string_view CutsceneEditorPlugin::title() const
{
   return "cutscene editor";
}

void CutsceneEditorPlugin::drawUi()
{
   _panel.draw();
}
