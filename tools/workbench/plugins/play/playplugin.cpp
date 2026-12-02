#include "playplugin.h"

#include <algorithm>
#include <format>

#include "imgui.h"

#include "icons.h"
#include "theme.h"
#include "widgets.h"

namespace
{
// the game refuses windows smaller than its 640x360 view
constexpr auto minimum_window_width = 640;
constexpr auto minimum_window_height = 360;

constexpr auto page_width = 520.0f;

void drawHint(const char* text)
{
   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped("%s", text);
   ImGui::PopStyleColor();
}
}  // namespace

PlayPlugin::PlayPlugin(GameSession& session) : _session(session)
{
}

std::string_view PlayPlugin::commandName() const
{
   return "play";
}

std::string_view PlayPlugin::title() const
{
   return "Run Setup";
}

std::string_view PlayPlugin::category() const
{
   return "run";
}

std::string_view PlayPlugin::description() const
{
   return "How the toolbar's Play starts the game, and every platform to build or start.";
}

char16_t PlayPlugin::icon() const
{
   return Icon::play;
}

void PlayPlugin::drawUi()
{
   ImGui::BeginChild("run setup", {page_width, 0.0f});
   drawPlatformSection();
   drawLevelSection();
   drawWindowSection();
   ImGui::EndChild();
}

void PlayPlugin::drawPlatformSection()
{
   ImGui::SeparatorText("Platforms");

   const auto is_busy = _session.isBusy();

   if (ImGui::BeginTable("platforms", 3, ImGuiTableFlags_SizingFixedFit))
   {
      ImGui::TableSetupColumn("platform", ImGuiTableColumnFlags_WidthStretch);
      for (const auto platform : all_platforms)
      {
         ImGui::PushID(static_cast<int>(platform));
         ImGui::TableNextRow();

         ImGui::TableNextColumn();
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(std::format("{}  {}", iconText(platformIcon(platform)), platformName(platform)).c_str());

         ImGui::TableNextColumn();
         ImGui::BeginDisabled(is_busy || !_session.hasRepository());
         if (iconButton(Icon::build, "Build"))
         {
            _session.build(platform);
         }
         ImGui::EndDisabled();

         ImGui::TableNextColumn();
         ImGui::BeginDisabled(is_busy);
         if (iconButton(Icon::play, "Start", ButtonRole::Primary))
         {
            _session.start(platform);
         }
         ImGui::EndDisabled();

         ImGui::PopID();
      }
      ImGui::EndTable();
   }

   if (!_session.hasRepository())
   {
      drawHint("Set the engine repository in Settings to build.");
   }

   drawHint("The Windows game is the executable set in Settings, or the last Windows build or deploy.");
}

void PlayPlugin::drawLevelSection()
{
   ImGui::SeparatorText("Level");
   drawHint("The level and checkpoint to start in are chosen in the toolbar.");
   if (iconButton(Icon::refresh, "Reload levels.json"))
   {
      _session.reloadLevelNames();
   }
}

void PlayPlugin::drawWindowSection()
{
   auto& choices = _session.launchChoices();

   ImGui::SeparatorText("Window");
   ImGui::Checkbox("Windowed", &choices._is_windowed);
   ImGui::Checkbox("Window size", &choices._is_window_size_set);

   ImGui::BeginDisabled(!choices._is_window_size_set);
   if (ImGui::InputInt("Width", &choices._window_width))
   {
      choices._window_width = std::max(choices._window_width, minimum_window_width);
   }
   if (ImGui::InputInt("Height", &choices._window_height))
   {
      choices._window_height = std::max(choices._window_height, minimum_window_height);
   }
   ImGui::EndDisabled();

   ImGui::Checkbox("Skip the splash screen", &choices._is_splash_screen_skipped);

   drawHint("These apply to the Windows and Linux game for this run only; the player's settings stay as they are.");
}
