#pragma once

#include "ambientocclusionpanel.h"
#include "plugin.h"

/// \brief turns a rasterized level layer into the shadow texture the ambient occlusion layer uses
class AmbientOcclusionPlugin : public Plugin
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
   AmbientOcclusionPanel _panel;
};
