#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "levelselection.h"
#include "plugin.h"
#include "widgets.h"

/// \brief writes levels.json and puts levels into the save slots, to start the game in any level
///
/// works on the `data` directory next to where the tool was started, the game directory
class LevelSelectorPlugin : public Plugin
{
public:
   LevelSelectorPlugin();

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;

private:
   std::filesystem::path _data_directory;
   std::vector<LevelEntry> _levels;
   StatusMessage _status;
};
