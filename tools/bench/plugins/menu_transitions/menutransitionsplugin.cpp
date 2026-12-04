#include "menutransitionsplugin.h"
#include "icons.h"

std::string_view MenuTransitionsPlugin::commandName() const
{
   return "menu_transitions";
}

std::string_view MenuTransitionsPlugin::title() const
{
   return "Menu Transitions";
}

std::string_view MenuTransitionsPlugin::category() const
{
   return "configuration";
}

std::string_view MenuTransitionsPlugin::description() const
{
   return "Edits how one menu screen gives way to the next; a running development build picks up a save at once.";
}

char16_t MenuTransitionsPlugin::icon() const
{
   return Icon::next;
}

void MenuTransitionsPlugin::drawUi()
{
   _panel.draw();
}
