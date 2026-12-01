#pragma once

#include <optional>
#include <string>

#include "flowfield.h"
#include "previewtexture.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief generates the flow field textures that steer the dust particles
class FlowFieldPlugin : public WorkbenchPlugin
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
   void drawSettings();
   void drawPreview();
   void regenerate();

   FlowFieldShape _shape = FlowFieldShape::InwardSpiral;
   int _size = 256;
   std::string _output_path = "flowfield.png";
   std::optional<sf::Image> _field;
   std::optional<PreviewTexture> _preview;
   bool _show_arrows = true;
   StatusMessage _status;
};
