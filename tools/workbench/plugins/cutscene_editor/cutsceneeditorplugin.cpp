#include "cutsceneeditorplugin.h"
#include "icons.h"

std::string_view CutsceneEditorPlugin::commandName() const
{
   return "cutscene_editor";
}

std::string_view CutsceneEditorPlugin::title() const
{
   return "Cutscene Editor";
}

std::string_view CutsceneEditorPlugin::category() const
{
   return "sprites and scenes";
}

std::string_view CutsceneEditorPlugin::description() const
{
   return "Edits cutscene files on a timeline.";
}

char16_t CutsceneEditorPlugin::icon() const
{
   return Icon::camera;
}

void CutsceneEditorPlugin::drawUi()
{
   _panel.draw();
}
