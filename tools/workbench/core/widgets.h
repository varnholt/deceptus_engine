#pragma once

#include <string>
#include <string_view>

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

/// \brief draws the message with an icon and colour matching its kind; nothing for an empty one
void drawStatusMessage(const StatusMessage& message);
