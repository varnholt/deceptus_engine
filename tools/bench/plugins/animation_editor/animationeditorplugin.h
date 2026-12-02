#pragma once

#include "animationeditorpanel.h"
#include "workbenchplugin.h"

/// \brief plays the sprite animations of an animation json file and edits their frames, origin and timing
class AnimationEditorPlugin : public WorkbenchPlugin
{
public:
   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;

private:
   AnimationEditorPanel _panel;
};
