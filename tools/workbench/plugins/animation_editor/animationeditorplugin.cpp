#include "animationeditorplugin.h"
#include "icons.h"

std::string_view AnimationEditorPlugin::commandName() const
{
   return "animation_editor";
}

std::string_view AnimationEditorPlugin::title() const
{
   return "Animation Editor";
}

std::string_view AnimationEditorPlugin::category() const
{
   return "sprites and scenes";
}

std::string_view AnimationEditorPlugin::description() const
{
   return "Plays sprite animations and edits their frames, origin and timing.";
}

char16_t AnimationEditorPlugin::icon() const
{
   return Icon::animation;
}

void AnimationEditorPlugin::drawUi()
{
   _panel.draw();
}
