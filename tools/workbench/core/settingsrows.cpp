#include "settingsrows.h"

#include <algorithm>
#include <format>

#include "imgui.h"

#include "textinput.h"
#include "theme.h"
#include "widgets.h"

namespace
{

// the field shows the exact value, the slider gets the room to tune it, the name the rest
constexpr float field_width_ratio = 0.22f;
constexpr float slider_width_ratio = 0.38f;
constexpr float wide_widget_width_ratio = field_width_ratio + slider_width_ratio;
constexpr int multiline_text_rows = 4;
constexpr int help_pane_text_lines = 3;
constexpr auto* number_format = "%.4g";
constexpr auto* idle_help_text = "Point at a setting to read what it does.";

std::string widgetId(std::string_view prefix, std::string_view id)
{
   return std::format("##{}{}", prefix, id);
}

}  // namespace

void SettingsRows::begin(std::string_view id)
{
   _hovered_this_frame.reset();
   _edited_this_frame.reset();

   // the rows scroll, the help pane does not: a negative height ends the child that far above the
   // bottom of the window
   ImGui::BeginChild(std::string{id}.c_str(), ImVec2{0.0f, -helpPaneHeight()}, ImGuiChildFlags_None);
}

void SettingsRows::end()
{
   ImGui::EndChild();
   ImGui::Separator();

   // the row being edited wins over the one merely pointed at, so dragging a slider past other
   // rows keeps explaining the value that changes
   _shown = _edited_this_frame.has_value() ? _edited_this_frame : _hovered_this_frame;
   if (!_shown.has_value())
   {
      drawHint(idle_help_text);
      return;
   }

   ImGui::TextUnformatted(_shown->_label.c_str());
   if (!_shown->_range_text.empty())
   {
      ImGui::SameLine();
      ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
      ImGui::TextUnformatted(std::format("({})", _shown->_range_text).c_str());
      ImGui::PopStyleColor();
   }
   ImGui::TextWrapped("%s", _shown->_help.c_str());
}

void SettingsRows::groupHeader(std::string_view title)
{
   ImGui::SeparatorText(std::string{title}.c_str());
}

bool SettingsRows::floatRow(const SettingsRowInfo& info, double& value, double slider_minimum, double slider_maximum, double step)
{
   ImGui::PushID(std::string{info._id}.c_str());
   const auto available_width = ImGui::GetContentRegionAvail().x;

   ImGui::SetNextItemWidth(available_width * field_width_ratio);
   auto is_changed = ImGui::InputDouble(widgetId("field", info._id).c_str(), &value, step, step * 10.0, number_format);
   captureHelp(info);

   ImGui::SameLine();
   ImGui::SetNextItemWidth(available_width * slider_width_ratio);
   is_changed |= ImGui::SliderScalar(
      widgetId("slider", info._id).c_str(), ImGuiDataType_Double, &value, &slider_minimum, &slider_maximum, number_format
   );
   captureHelp(info);

   drawLabelAndProblem(info);
   ImGui::PopID();
   return is_changed;
}

bool SettingsRows::intRow(const SettingsRowInfo& info, std::int64_t& value, std::int64_t slider_minimum, std::int64_t slider_maximum)
{
   ImGui::PushID(std::string{info._id}.c_str());
   const auto available_width = ImGui::GetContentRegionAvail().x;
   constexpr std::int64_t step = 1;
   constexpr std::int64_t fast_step = 10;

   ImGui::SetNextItemWidth(available_width * field_width_ratio);
   auto is_changed = ImGui::InputScalar(widgetId("field", info._id).c_str(), ImGuiDataType_S64, &value, &step, &fast_step);
   captureHelp(info);

   ImGui::SameLine();
   ImGui::SetNextItemWidth(available_width * slider_width_ratio);
   is_changed |= ImGui::SliderScalar(widgetId("slider", info._id).c_str(), ImGuiDataType_S64, &value, &slider_minimum, &slider_maximum);
   captureHelp(info);

   drawLabelAndProblem(info);
   ImGui::PopID();
   return is_changed;
}

bool SettingsRows::boolRow(const SettingsRowInfo& info, bool& value)
{
   const auto is_changed = ImGui::Checkbox(widgetId("check", info._id).c_str(), &value);
   captureHelp(info);
   drawLabelAndProblem(info);
   return is_changed;
}

bool SettingsRows::textRow(const SettingsRowInfo& info, std::string& value)
{
   ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * wide_widget_width_ratio);
   const auto is_changed = inputText(widgetId("text", info._id).c_str(), value);
   captureHelp(info);
   drawLabelAndProblem(info);
   return is_changed;
}

bool SettingsRows::multilineTextRow(const SettingsRowInfo& info, std::string& value)
{
   const ImVec2 size{ImGui::GetContentRegionAvail().x * wide_widget_width_ratio, ImGui::GetTextLineHeight() * multiline_text_rows};
   const auto is_changed = inputTextMultiline(widgetId("multiline", info._id).c_str(), value, size);
   captureHelp(info);
   drawLabelAndProblem(info);
   return is_changed;
}

bool SettingsRows::choiceRow(const SettingsRowInfo& info, std::string& value, std::span<const std::string> choices)
{
   auto is_changed = false;
   ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * wide_widget_width_ratio);
   if (ImGui::BeginCombo(widgetId("choice", info._id).c_str(), value.c_str()))
   {
      for (const auto& choice : choices)
      {
         const auto is_selected = (choice == value);
         if (ImGui::Selectable(choice.c_str(), is_selected) && !is_selected)
         {
            value = choice;
            is_changed = true;
         }
      }
      ImGui::EndCombo();
   }
   captureHelp(info);
   drawLabelAndProblem(info);
   return is_changed;
}

bool SettingsRows::colourRow(const SettingsRowInfo& info, std::array<float, 4>& rgba, bool has_alpha)
{
   ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * wide_widget_width_ratio);
   const auto id = widgetId("colour", info._id);
   const auto is_changed = has_alpha ? ImGui::ColorEdit4(id.c_str(), rgba.data()) : ImGui::ColorEdit3(id.c_str(), rgba.data());
   captureHelp(info);
   drawLabelAndProblem(info);
   return is_changed;
}

void SettingsRows::readOnlyRow(const SettingsRowInfo& info, std::string_view text)
{
   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextUnformatted(text.data(), text.data() + text.size());
   ImGui::PopStyleColor();
   captureHelp(info);
   drawLabelAndProblem(info);
}

void SettingsRows::captureHelp(const SettingsRowInfo& info)
{
   const auto is_edited = ImGui::IsItemActive();
   if (!is_edited && !ImGui::IsItemHovered())
   {
      return;
   }

   auto& target = is_edited ? _edited_this_frame : _hovered_this_frame;
   target = HelpEntry{std::string{info._label}, std::string{info._help}, std::string{info._range_text}};
}

void SettingsRows::drawLabelAndProblem(const SettingsRowInfo& info)
{
   ImGui::SameLine();
   if (info._is_dimmed)
   {
      ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   }
   ImGui::TextUnformatted(info._label.data(), info._label.data() + info._label.size());
   if (info._is_dimmed)
   {
      ImGui::PopStyleColor();
   }
   captureHelp(info);

   if (!info._problem.empty())
   {
      ImGui::PushStyleColor(ImGuiCol_Text, errorTextColour());
      ImGui::TextWrapped("%.*s", static_cast<int>(info._problem.size()), info._problem.data());
      ImGui::PopStyleColor();
   }
}

float SettingsRows::helpPaneHeight() const
{
   // the pane is never shorter than a few lines, so the rows above do not jump for every short
   // help text the pointer passes; it is sized from the previous frame's text, as the current one
   // is only known once the rows are drawn
   const auto& style = ImGui::GetStyle();
   auto lines = help_pane_text_lines;
   if (_shown.has_value())
   {
      const auto help_height = ImGui::CalcTextSize(_shown->_help.c_str(), nullptr, false, ImGui::GetContentRegionAvail().x).y;
      lines = std::max(lines, 1 + static_cast<int>(help_height / ImGui::GetTextLineHeight()));
   }
   return (static_cast<float>(lines) * ImGui::GetTextLineHeightWithSpacing()) + (style.ItemSpacing.y * 2.0f) + style.SeparatorTextPadding.y;
}
