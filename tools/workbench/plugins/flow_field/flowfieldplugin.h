#pragma once

#include <optional>
#include <string>

#include "filepicker.h"
#include "flowfield.h"
#include "previewtexture.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief edits the lua scripts that describe flow fields and turns them into the textures that
/// steer the dust particles
class FlowFieldPlugin : public WorkbenchPlugin
{
public:
   FlowFieldPlugin();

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
   void drawEditorAndPreview();
   void drawPreview();
   void loadScript(const std::filesystem::path& path);
   void saveScript();
   void saveTexture();
   void regenerate();

   FilePicker _script_picker{".lua"};
   std::string _script;
   std::string _script_path;  //!< where Save Script writes; empty until a script was opened or named
   int _size = 256;
   std::string _output_path = "flowfield.png";
   std::optional<sf::Image> _field;
   std::optional<PreviewTexture> _preview;
   bool _show_arrows = true;
   bool _is_generated = false;  //!< the preview was made from the script once, on the first draw
   StatusMessage _status;
};
