#pragma once

#include "rasterizelayerpanel.h"
#include "workbenchplugin.h"

/// \brief draws one tile layer of a tmx map into a png, the first step of the ambient occlusion pipeline
class RasterizeLayerPlugin : public WorkbenchPlugin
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
   RasterizeLayerPanel _panel;
};
