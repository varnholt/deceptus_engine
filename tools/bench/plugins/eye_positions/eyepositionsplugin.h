#pragma once

#include "eyepositionspanel.h"
#include "workbenchplugin.h"

/// \brief regenerates data/sprites/eye_positions.json, the point of every player frame the head torch
///        helmet and beam are placed from, and reviews it frame by frame
class EyePositionsPlugin : public WorkbenchPlugin
{
public:
   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;
   [[nodiscard]] int runCommandLine(const CommandLine& command_line) override;
   void printUsage() const override;

private:
   EyePositionsPanel _panel;
};
