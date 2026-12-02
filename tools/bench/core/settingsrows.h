#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

/// \brief what a row shows besides its value: the name, the help pane text and a problem
struct SettingsRowInfo
{
   std::string_view _id;          //!< unique within the rows, such as a json pointer
   std::string_view _label;       //!< the name drawn after the widgets
   std::string_view _help;        //!< shown in the help pane while the row is pointed at
   std::string_view _range_text;  //!< such as "0 to 1, seconds", shown next to the name in the pane
   std::string_view _problem;     //!< drawn under the row in the error colour when not empty
   bool _is_dimmed = false;       //!< for values that use their default or have no effect
};

/// \brief rows of named settings with a help pane under them, like the game's own debug editors
///
/// a number is edited by a field for exact input next to a slider for quick tuning. the help pane
/// explains the row under the pointer or, while a slider is dragged or a field is typed into, the
/// row being edited: a tooltip would vanish as soon as the drag starts, which is exactly when the
/// explanation is wanted. the rows know nothing about files; callers map values in and out.
///
/// usage per frame: begin, any rows and group headers, end. every row returns true in the frame
/// its value was changed.
class SettingsRows
{
public:
   /// \brief starts the scrolling region of the rows, leaving room for the help pane below
   void begin(std::string_view id);

   /// \brief ends the rows and draws the help pane
   void end();

   void groupHeader(std::string_view title);

   [[nodiscard]] bool floatRow(const SettingsRowInfo& info, double& value, double slider_minimum, double slider_maximum, double step);
   [[nodiscard]] bool intRow(const SettingsRowInfo& info, std::int64_t& value, std::int64_t slider_minimum, std::int64_t slider_maximum);
   [[nodiscard]] bool boolRow(const SettingsRowInfo& info, bool& value);
   [[nodiscard]] bool textRow(const SettingsRowInfo& info, std::string& value);
   [[nodiscard]] bool multilineTextRow(const SettingsRowInfo& info, std::string& value);
   [[nodiscard]] bool choiceRow(const SettingsRowInfo& info, std::string& value, std::span<const std::string> choices);

   /// \brief a colour picker; the alpha channel is shown only when has_alpha is true
   [[nodiscard]] bool colourRow(const SettingsRowInfo& info, std::array<float, 4>& rgba, bool has_alpha);

   /// \brief a value that cannot be edited here, such as a key the docs do not describe
   void readOnlyRow(const SettingsRowInfo& info, std::string_view text);

private:
   struct HelpEntry
   {
      std::string _label;
      std::string _help;
      std::string _range_text;
   };

   /// \brief records the row's help when the widget just drawn is hovered or being edited
   /// \note called after each widget of a row, because imgui reports state for the last item only
   void captureHelp(const SettingsRowInfo& info);

   void drawLabelAndProblem(const SettingsRowInfo& info);
   [[nodiscard]] float helpPaneHeight() const;

   std::optional<HelpEntry> _hovered_this_frame;
   std::optional<HelpEntry> _edited_this_frame;
   std::optional<HelpEntry> _shown;
};
