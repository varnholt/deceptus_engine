#include "outputpanel.h"

#include <algorithm>
#include <format>

#include "imgui.h"

#include "icons.h"
#include "textinput.h"
#include "theme.h"
#include "widgets.h"

namespace
{
constexpr auto splitter_thickness = 6.0f;
constexpr auto minimum_open_height = 120.0f;

// the page above keeps at least this much room however far the panel is dragged up
constexpr auto minimum_page_height = 200.0f;

constexpr auto filter_width = 220.0f;
constexpr auto header_spacing = 12.0f;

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
}  // namespace

float OutputPanel::height() const
{
   const auto header_height = ImGui::GetFrameHeightWithSpacing();
   return _is_open ? (_open_height + splitter_thickness + header_height) : header_height;
}

void OutputPanel::open()
{
   _is_open = true;
}

void OutputPanel::draw(OutputLog& log)
{
   if (log.takeAttentionRequest())
   {
      open();
   }

   if (_is_open)
   {
      drawSplitter();
   }

   drawHeader(log);

   if (_is_open)
   {
      drawLines(log);
   }
}

void OutputPanel::drawSplitter()
{
   ImGui::InvisibleButton("output splitter", {-1.0f, splitter_thickness});
   if (ImGui::IsItemHovered() || ImGui::IsItemActive())
   {
      ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
   }

   if (ImGui::IsItemActive())
   {
      const auto maximum_height = std::max(minimum_open_height, ImGui::GetMainViewport()->WorkSize.y - minimum_page_height);
      _open_height = std::clamp(_open_height - ImGui::GetIO().MouseDelta.y, minimum_open_height, maximum_height);
   }
}

void OutputPanel::drawHeader(OutputLog& log)
{
   if (iconOnlyButton("toggle output", _is_open ? Icon::move_down : Icon::move_up, _is_open ? "Hide output" : "Show output"))
   {
      _is_open = !_is_open;
   }

   ImGui::SameLine();
   ImGui::AlignTextToFramePadding();
   ImGui::TextUnformatted("Output");

   if (log.errorCount() > 0)
   {
      ImGui::SameLine(0.0f, header_spacing);
      ImGui::TextColored(errorTextColour(), "%s", std::format("{} errors", log.errorCount()).c_str());
   }

   if (log.warningCount() > 0)
   {
      ImGui::SameLine(0.0f, header_spacing);
      ImGui::TextColored(warningTextColour(), "%s", std::format("{} warnings", log.warningCount()).c_str());
   }

   if (!_is_open)
   {
      // closed, the panel still shows where the running task is
      if (!log.lines().empty())
      {
         ImGui::SameLine(0.0f, header_spacing);
         ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
         ImGui::TextUnformatted(log.lines().back()._text.c_str());
         ImGui::PopStyleColor();
      }
      return;
   }

   ImGui::SameLine(0.0f, header_spacing);
   ImGui::SetNextItemWidth(filter_width);
   inputText("Filter", _filter);
   ImGui::SameLine();
   ImGui::Checkbox("Follow", &_is_following);
   ImGui::SameLine();
   if (iconButton(Icon::remove, "Clear"))
   {
      log.clear();
   }
}

void OutputPanel::drawLines(const OutputLog& log)
{
   ImGui::BeginChild("output lines", {0.0f, _open_height}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
   if (log.lines().empty())
   {
      drawEmptyState(Icon::document, "No Output Yet", "Builds, the running game and the workbench's tasks write here.");
   }

   ImGui::PushFont(workbenchFonts()._code);
   for (const auto& line : log.lines())
   {
      if (!matchesFilter(line, _filter))
      {
         continue;
      }

      ImGui::PushStyleColor(ImGuiCol_Text, textColour(line._level));
      ImGui::TextUnformatted(line._text.c_str());
      ImGui::PopStyleColor();
   }
   ImGui::PopFont();

   // like tail -f: new lines keep the end in view, unless the log has been scrolled up to read
   // something; scrolling back down to the end follows again
   if (_is_following && (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()))
   {
      ImGui::SetScrollHereY(1.0f);
   }
   ImGui::EndChild();
}
