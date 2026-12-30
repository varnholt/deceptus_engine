#include "gametoolbar.h"

#include <algorithm>
#include <format>
#include <string>

#include "imgui.h"

#include "browser.h"
#include "icons.h"
#include "levellist.h"
#include "theme.h"
#include "widgets.h"

namespace
{
constexpr auto main_menu_label = "Main menu";
constexpr auto platform_combo_width = 170.0f;
constexpr auto level_combo_width = 200.0f;
constexpr auto checkpoint_width = 90.0f;
constexpr auto group_spacing = 16.0f;
constexpr auto build_tools_dialog_width = 560.0f;

constexpr auto start_shortcut = ImGuiKey_F5;
constexpr auto stop_shortcut = ImGuiMod_Shift | ImGuiKey_F5;
constexpr auto build_shortcut = ImGuiMod_Ctrl | ImGuiKey_B;

std::string platformLabel(Platform platform)
{
   return std::format("{}  {}", iconText(platformIcon(platform)), platformName(platform));
}

void drawPlatformCombo(GameSession& session)
{
   ImGui::SetNextItemWidth(platform_combo_width);
   if (!ImGui::BeginCombo("##platform", platformLabel(session.selectedPlatform()).c_str()))
   {
      return;
   }

   for (const auto platform : availablePlatforms())
   {
      if (ImGui::Selectable(platformLabel(platform).c_str(), platform == session.selectedPlatform()))
      {
         session.selectPlatform(platform);
      }
   }
   ImGui::EndCombo();
}

void drawLevelCombo(GameSession& session)
{
   auto& choices = session.launchChoices();
   const auto& level_names = session.levelNames();
   const auto has_level = (choices._selected_level_index >= 0) && (choices._selected_level_index < static_cast<int>(level_names.size()));
   const auto selected_label = has_level ? levelLabel(level_names[choices._selected_level_index]) : std::string{main_menu_label};

   ImGui::SetNextItemWidth(level_combo_width);
   if (ImGui::BeginCombo("##level", selected_label.c_str()))
   {
      if (ImGui::Selectable(main_menu_label, !has_level))
      {
         choices._selected_level_index = -1;
      }

      for (auto level_index = 0; level_index < static_cast<int>(level_names.size()); level_index++)
      {
         ImGui::PushID(level_index);
         if (ImGui::Selectable(levelLabel(level_names[level_index]).c_str(), level_index == choices._selected_level_index))
         {
            choices._selected_level_index = level_index;
         }
         ImGui::PopID();
      }
      ImGui::EndCombo();
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(!has_level);
   ImGui::Checkbox("Checkpoint", &choices._is_checkpoint_set);
   ImGui::SameLine();
   ImGui::BeginDisabled(!choices._is_checkpoint_set);
   ImGui::SetNextItemWidth(checkpoint_width);
   if (ImGui::InputInt("##checkpoint", &choices._checkpoint_index))
   {
      choices._checkpoint_index = std::max(choices._checkpoint_index, 0);
   }
   ImGui::EndDisabled();
   ImGui::EndDisabled();
}

void drawOpenInTiledButton(GameSession& session)
{
   const auto map_file = session.selectedLevelMap();
   const auto has_tiled = session.tiledExecutable().has_value();
   const auto tooltip = !has_tiled             ? std::string{"Tiled was not found; set it in Settings"}
                        : map_file.has_value() ? std::format("Open {} in Tiled", map_file->filename().string())
                                               : std::string{"Pick a level to open its map in Tiled"};

   ImGui::BeginDisabled(!has_tiled || !map_file.has_value());
   if (iconOnlyButton("open in tiled", Icon::open, tooltip) && map_file.has_value())
   {
      session.openInTiled(*map_file);
   }
   ImGui::EndDisabled();
}

void drawRunButtons(GameSession& session)
{
   const auto platform = session.selectedPlatform();

   ImGui::BeginDisabled(session.isBusy());
   if (iconButton(Icon::play, "Play", ButtonRole::Primary))
   {
      session.start(platform);
   }
   ImGui::SetItemTooltip("Start %s (F5)", std::string{platformName(platform)}.c_str());
   ImGui::EndDisabled();

   ImGui::SameLine();
   ImGui::BeginDisabled(!session.isRunning());
   if (iconButton(Icon::stop, "Stop"))
   {
      session.stop();
   }
   ImGui::SetItemTooltip("Stop the build or game (Shift+F5)");
   ImGui::EndDisabled();

   ImGui::SameLine();
   ImGui::BeginDisabled(session.isBusy() || !session.hasRepository());
   if (iconButton(Icon::build, "Build"))
   {
      session.build(platform);
   }
   ImGui::SetItemTooltip("Build %s (Ctrl+B)", std::string{platformName(platform)}.c_str());
   ImGui::EndDisabled();
}

/// \brief what the offered tools are needed for, e.g. "Building the Linux game"
std::string describePurpose(const BuildToolsOffer& offer)
{
   const auto* verb = (offer._purpose == ToolPurpose::Build) ? "Building" : "Starting";
   return std::format("{} the {} game", verb, platformName(offer._platform));
}

/// \brief asks before installing what a build or start lacks; it goes on by itself once that is installed
void drawBuildToolsDialog(GameSession& session)
{
   constexpr auto popup_id = "Install Missing Programs";
   const auto& offer = session.buildToolsOffer();
   if (!offer.has_value())
   {
      return;
   }

   if (!ImGui::IsPopupOpen(popup_id))
   {
      ImGui::OpenPopup(popup_id);
   }

   if (!ImGui::BeginPopupModal(popup_id, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
   {
      return;
   }

   ImGui::PushTextWrapPos(build_tools_dialog_width);
   ImGui::TextUnformatted(
      std::format("{} needs programs this PC does not have. They can be installed now with winget:", describePurpose(*offer)).c_str()
   );
   for (const auto& tool : offer->_tools)
   {
      ImGui::PushID(tool._name.c_str());
      ImGui::SeparatorText(tool._name.c_str());
      drawHint(tool._hint);
      if (!tool._next_step.empty())
      {
         drawHint(std::format("Afterwards: {}.", tool._next_step));
      }
      if (iconButton(Icon::globe, "License Terms"))
      {
         openInBrowser(tool._license_address);
      }
      ImGui::PopID();
   }
   ImGui::Separator();
   ImGui::TextUnformatted("Installing them accepts these license terms.");
   ImGui::PopTextWrapPos();

   if (iconButton(Icon::download, "Accept and Install", ButtonRole::Primary))
   {
      session.installBuildTools();
      ImGui::CloseCurrentPopup();
   }

   ImGui::SameLine();
   if (iconButton(Icon::cancel, "Cancel"))
   {
      session.declineBuildTools();
      ImGui::CloseCurrentPopup();
   }

   ImGui::EndPopup();
}

/// \return whether the status was clicked
bool drawStatus(const GameSession& session)
{
   const auto& status = session.status();
   if (status._kind == StatusMessage::Kind::None)
   {
      return false;
   }

   ImGui::PushStyleColor(ImGuiCol_Text, textColour(status._kind));
   const auto is_clicked =
      ImGui::Selectable(status._text.c_str(), false, ImGuiSelectableFlags_None, ImGui::CalcTextSize(status._text.c_str()));
   ImGui::PopStyleColor();
   ImGui::SetItemTooltip("Show the output");
   return is_clicked;
}
}  // namespace

ToolbarRequest drawGameToolbar(GameSession& session)
{
   ToolbarRequest request;

   ImGui::AlignTextToFramePadding();
   drawPlatformCombo(session);
   ImGui::SameLine(0.0f, group_spacing);
   drawLevelCombo(session);
   ImGui::SameLine();
   drawOpenInTiledButton(session);
   ImGui::SameLine(0.0f, group_spacing);
   drawRunButtons(session);
   ImGui::SameLine(0.0f, group_spacing);
   ImGui::AlignTextToFramePadding();
   request._is_output_requested = drawStatus(session);
   drawBuildToolsDialog(session);

   return request;
}

void handleGameShortcuts(GameSession& session)
{
   const auto platform = session.selectedPlatform();

   if (ImGui::Shortcut(stop_shortcut, ImGuiInputFlags_RouteGlobal) && session.isRunning())
   {
      session.stop();
      return;
   }

   if (ImGui::Shortcut(start_shortcut, ImGuiInputFlags_RouteGlobal) && !session.isBusy())
   {
      session.start(platform);
      return;
   }

   if (ImGui::Shortcut(build_shortcut, ImGuiInputFlags_RouteGlobal) && !session.isBusy() && session.hasRepository())
   {
      session.build(platform);
   }
}
