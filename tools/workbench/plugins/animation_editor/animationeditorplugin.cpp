#include "animationeditorplugin.h"

std::string_view AnimationEditorPlugin::commandName() const
{
   return "animation_editor";
}

std::string_view AnimationEditorPlugin::title() const
{
   return "animation editor";
}

void AnimationEditorPlugin::drawUi()
{
   _panel.draw();
}
