#include "widgets.h"

#include <algorithm>
#include <cctype>

#include "imgui.h"

#include "icons.h"
#include "theme.h"

namespace
{
constexpr auto icon_label_spacing = 8.0f;
constexpr auto empty_state_line_spacing = 6.0f;
constexpr auto empty_state_hint_width = 360.0f;

float iconWidth(ImFont* icon_font, const std::string& icon_text)
{
   return (icon_font != nullptr) ? icon_font->CalcTextSizeA(icon_font->FontSize, FLT_MAX, 0.0f, icon_text.c_str()).x : 0.0f;
}

void drawIcon(ImFont* icon_font, const std::string& icon_text, ImVec2 position, ImU32 colour)
{
   if (icon_font != nullptr)
   {
      ImGui::GetWindowDrawList()->AddText(icon_font, icon_font->FontSize, position, colour, icon_text.c_str());
   }
}

void pushPrimaryButtonColours()
{
   const auto& accent = ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab);
   const auto& accent_hovered = ImGui::GetStyleColorVec4(ImGuiCol_SliderGrabActive);
   ImGui::PushStyleColor(ImGuiCol_Button, accent);
   ImGui::PushStyleColor(ImGuiCol_ButtonHovered, accent_hovered);
   ImGui::PushStyleColor(ImGuiCol_ButtonActive, accent);
   ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
}

constexpr auto primary_button_colour_count = 4;
}  // namespace

bool iconButton(char16_t icon, std::string_view label, ButtonRole role)
{
   const auto& fonts = workbenchFonts();
   const auto icon_text = iconText(icon);
   const std::string label_text{label};

   const auto& style = ImGui::GetStyle();
   const auto icon_width = iconWidth(fonts._icon, icon_text);
   const auto label_size = ImGui::CalcTextSize(label_text.c_str(), nullptr, true);
   const auto gap = (icon_width > 0.0f) ? icon_label_spacing : 0.0f;
   const ImVec2 button_size{icon_width + gap + label_size.x + (2.0f * style.FramePadding.x), ImGui::GetFrameHeight()};

   const auto is_primary = (role == ButtonRole::Primary);
   if (is_primary)
   {
      pushPrimaryButtonColours();
   }

   const auto button_id = "##" + label_text;
   const auto pressed = ImGui::Button(button_id.c_str(), button_size);

   const auto top_left = ImGui::GetItemRectMin();
   // inside BeginDisabled imgui scales the global alpha, which GetColorU32 applies
   const auto text_colour = ImGui::GetColorU32(ImGuiCol_Text);
   const auto icon_top = top_left.y + ((button_size.y - ((fonts._icon != nullptr) ? fonts._icon->FontSize : 0.0f)) / 2.0f);
   drawIcon(fonts._icon, icon_text, {top_left.x + style.FramePadding.x, icon_top}, text_colour);

   const ImVec2 label_position{top_left.x + style.FramePadding.x + icon_width + gap, top_left.y + style.FramePadding.y};
   ImGui::GetWindowDrawList()->AddText(label_position, text_colour, label_text.c_str());

   if (is_primary)
   {
      ImGui::PopStyleColor(primary_button_colour_count);
   }

   return pressed;
}

bool iconOnlyButton(std::string_view id, char16_t icon, std::string_view tooltip, bool is_active)
{
   if (is_active)
   {
      ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Header));
   }

   const auto& fonts = workbenchFonts();
   const auto icon_text = iconText(icon);
   const auto side = ImGui::GetFrameHeight();

   const auto button_id = "##" + std::string{id};
   const auto pressed = ImGui::Button(button_id.c_str(), {side, side});

   const auto top_left = ImGui::GetItemRectMin();
   const auto icon_width = iconWidth(fonts._icon, icon_text);
   const auto icon_height = (fonts._icon != nullptr) ? fonts._icon->FontSize : 0.0f;
   drawIcon(
      fonts._icon,
      icon_text,
      {top_left.x + ((side - icon_width) / 2.0f), top_left.y + ((side - icon_height) / 2.0f)},
      ImGui::GetColorU32(ImGuiCol_Text)
   );

   if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
   {
      ImGui::SetTooltip("%s", std::string{tooltip}.c_str());
   }

   if (is_active)
   {
      ImGui::PopStyleColor();
   }

   return pressed;
}

void drawEmptyState(char16_t icon, std::string_view title, std::string_view hint)
{
   const auto& fonts = workbenchFonts();
   const auto available = ImGui::GetContentRegionAvail();
   const auto origin = ImGui::GetCursorScreenPos();
   const auto centre_x = origin.x + (available.x / 2.0f);
   const auto dim_colour = dimTextColour();

   const auto icon_text = iconText(icon);
   const auto icon_size = (fonts._heading_icon != nullptr) ? fonts._heading_icon->FontSize : 0.0f;
   const std::string title_text{title};
   const std::string hint_text{hint};
   const auto title_size = ImGui::CalcTextSize(title_text.c_str());
   const auto hint_size = ImGui::CalcTextSize(hint_text.c_str(), nullptr, false, empty_state_hint_width);

   const auto block_height = icon_size + title_size.y + hint_size.y + (2.0f * empty_state_line_spacing);
   auto y = origin.y + std::max(0.0f, (available.y - block_height) / 2.0f);

   auto* draw_list = ImGui::GetWindowDrawList();
   if (fonts._heading_icon != nullptr)
   {
      const auto icon_width = fonts._heading_icon->CalcTextSizeA(icon_size, FLT_MAX, 0.0f, icon_text.c_str()).x;
      draw_list->AddText(fonts._heading_icon, icon_size, {centre_x - (icon_width / 2.0f), y}, dim_colour, icon_text.c_str());
      y += icon_size + empty_state_line_spacing;
   }

   draw_list->AddText({centre_x - (title_size.x / 2.0f), y}, ImGui::GetColorU32(ImGuiCol_Text), title_text.c_str());
   y += title_size.y + empty_state_line_spacing;

   const auto hint_width = std::min(hint_size.x, empty_state_hint_width);
   draw_list->AddText(
      ImGui::GetFont(),
      ImGui::GetFontSize(),
      {centre_x - (hint_width / 2.0f), y},
      dim_colour,
      hint_text.c_str(),
      nullptr,
      empty_state_hint_width
   );
}

void drawHint(std::string_view text)
{
   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped("%.*s", static_cast<int>(text.size()), text.data());
   ImGui::PopStyleColor();
}

ImVec4 textColour(LogLine::Level level)
{
   switch (level)
   {
      case LogLine::Level::Warning:
         return warningTextColour();
      case LogLine::Level::Error:
         return errorTextColour();
      case LogLine::Level::Information:
         break;
   }

   return ImGui::GetStyleColorVec4(ImGuiCol_Text);
}

ImVec4 textColour(StatusMessage::Kind kind)
{
   switch (kind)
   {
      case StatusMessage::Kind::Success:
         return successTextColour();
      case StatusMessage::Kind::Error:
         return errorTextColour();
      case StatusMessage::Kind::Information:
      case StatusMessage::Kind::None:
         break;
   }

   return ImGui::GetStyleColorVec4(ImGuiCol_Text);
}

StatusMessage StatusMessage::information(std::string text)
{
   return {Kind::Information, std::move(text)};
}

StatusMessage StatusMessage::success(std::string text)
{
   return {Kind::Success, std::move(text)};
}

StatusMessage StatusMessage::error(std::string text)
{
   return {Kind::Error, std::move(text)};
}

void drawStatusMessage(const StatusMessage& message)
{
   if ((message._kind == StatusMessage::Kind::None) || message._text.empty())
   {
      return;
   }

   const auto& fonts = workbenchFonts();
   auto icon = Icon::information;
   auto colour = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);

   if (message._kind == StatusMessage::Kind::Success)
   {
      icon = Icon::success;
      colour = textColour(message._kind);
   }
   else if (message._kind == StatusMessage::Kind::Error)
   {
      icon = Icon::error;
      colour = textColour(message._kind);
   }

   ImGui::Spacing();
   if (fonts._icon != nullptr)
   {
      ImGui::PushFont(fonts._icon);
      ImGui::TextColored(colour, "%s", iconText(icon).c_str());
      ImGui::PopFont();
      ImGui::SameLine();
   }

   ImGui::PushStyleColor(ImGuiCol_Text, colour);
   // messages also come from deep inside the tools, so their first letter is capitalised here
   auto text = message._text;
   text.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(text.front())));
   ImGui::TextWrapped("%s", text.c_str());
   ImGui::PopStyleColor();
}
