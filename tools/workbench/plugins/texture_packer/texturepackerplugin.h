#pragma once

#include "texturepackerpanel.h"
#include "workbenchplugin.h"

/// \brief strips empty blocks from a texture and folds identical ones into an atlas plus uv file
class TexturePackerPlugin : public WorkbenchPlugin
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
   TexturePackerPanel _panel;
};
