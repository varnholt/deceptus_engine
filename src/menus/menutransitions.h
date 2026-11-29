#pragma once

#include "game/effects/screenswaptransition.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class FileWatcher;

/// \brief the transitions between menu screens, as described in a json file.
///
/// screens are named as in the file ("main", "options", ..., "none" for no menu at all), so this
/// knows the file format but nothing about the menu itself. a rule names a pair of screens, either of
/// them may be "*"; a switch uses the most specific rule that matches it, else the default. a rule
/// only has to give the values it changes, the others come from the default.
class MenuTransitions
{
public:
   MenuTransitions();
   ~MenuTransitions();

   /// \brief reads the transitions; without a readable file every switch is a cut.
   /// \param path the json file.
   void load(const std::filesystem::path& path);

   /// \brief reads the file again when it was saved since it was loaded (development builds only).
   void reloadIfChanged();

   /// \brief returns how a switch between two screens looks.
   /// \param from name of the screen that goes.
   /// \param to name of the screen that comes.
   /// \return the style of the most specific matching rule, else the default.
   ScreenSwapStyle find(const std::string& from, const std::string& to) const;

private:
   struct Rule
   {
      std::string _from;  //!< a screen name or "*"
      std::string _to;    //!< a screen name or "*"
      ScreenSwapStyle _style;
   };

   std::filesystem::path _path;
   ScreenSwapStyle _default;
   std::vector<Rule> _rules;
   std::unique_ptr<FileWatcher> _file_watcher;
};
