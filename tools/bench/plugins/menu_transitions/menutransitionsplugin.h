#pragma once

#include "menutransitionspanel.h"
#include "plugin.h"

/// \brief edits data/config/menu_transitions.json, how one menu screen gives way to the next, see doc/menu_transitions.md
class MenuTransitionsPlugin : public Plugin
{
public:
   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;

private:
   MenuTransitionsPanel _panel;  //!< the editor shown in the plugin's tab
};
