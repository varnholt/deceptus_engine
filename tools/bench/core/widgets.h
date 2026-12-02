#pragma once

#include <string>
#include <string_view>

#include "imgui.h"

#include "logline.h"

/// \brief the workbench's own widgets, built on imgui, so every plugin looks and behaves alike
///
/// labels follow one convention: buttons, menus and section headings in title case, field labels
/// and messages in sentence case

enum class ButtonRole
{
   Secondary,  //!< the default look
   Primary,    //!< the one action a page is for, such as save or pack, in the accent colour
};

/// \brief a button with an icon in front of its label
[[nodiscard]] bool iconButton(char16_t icon, std::string_view label, ButtonRole role = ButtonRole::Secondary);

/// \brief a square button showing only an icon; the tooltip names the action
/// \param is_active draws the button highlighted, for the selected option of a group of buttons
[[nodiscard]] bool iconOnlyButton(std::string_view id, char16_t icon, std::string_view tooltip, bool is_active = false);

/// \brief a large dim icon with a title and a hint, centred in the remaining region
void drawEmptyState(char16_t icon, std::string_view title, std::string_view hint);

/// \brief a dim, wrapped explanation below a field or a section, so hints look the same on every page
void drawHint(std::string_view text);

/// \brief the colour an output line of this level is drawn in
[[nodiscard]] ImVec4 textColour(LogLine::Level level);

/// \brief a one line result shown under a page's controls, such as "Saved level_ao.png"
struct StatusMessage
{
   enum class Kind
   {
      None,
      Information,
      Success,
      Error,
   };

   [[nodiscard]] static StatusMessage information(std::string text);
   [[nodiscard]] static StatusMessage success(std::string text);
   [[nodiscard]] static StatusMessage error(std::string text);

   Kind _kind = Kind::None;
   std::string _text;
};

/// \brief the colour a status message of this kind is drawn in on its own, such as in the toolbar,
///        where information reads as ordinary text
[[nodiscard]] ImVec4 textColour(StatusMessage::Kind kind);

/// \brief draws the message with an icon and colour matching its kind; nothing for an empty one
/// \details under a page's controls, information is dimmed so success and errors stand out
void drawStatusMessage(const StatusMessage& message);
