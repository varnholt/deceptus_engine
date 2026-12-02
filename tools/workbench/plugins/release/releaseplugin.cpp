#include "releaseplugin.h"

#include <format>

#include "imgui.h"

#include "icons.h"
#include "theme.h"
#include "widgets.h"

namespace
{
constexpr auto page_width = 560.0f;

void drawHint(const std::string& text)
{
   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped("%s", text.c_str());
   ImGui::PopStyleColor();
}
}  // namespace

ReleasePlugin::ReleasePlugin(GameSession& session) : _session(session)
{
}

std::string_view ReleasePlugin::commandName() const
{
   return "release";
}

std::string_view ReleasePlugin::title() const
{
   return "Release";
}

std::string_view ReleasePlugin::category() const
{
   return "ship";
}

std::string_view ReleasePlugin::description() const
{
   return "Deploys the Windows game to the folder it is run from, or packages the shipping game.";
}

char16_t ReleasePlugin::icon() const
{
   return Icon::package;
}

void ReleasePlugin::drawUi()
{
   ImGui::BeginChild("release", {page_width, 0.0f});
   drawDeploySection();
   drawPackageSection();
   ImGui::Spacing();
   drawStatusMessage(_session.status());
   ImGui::EndChild();
}

void ReleasePlugin::drawDeploySection()
{
   ImGui::SeparatorText("Deploy");

   const auto& deploy_directory = _session.settings()._deploy_directory;
   drawHint(
      "Copies the repository's data, the Windows game with the libraries and symbols next to it, and the workbench "
      "into the deploy folder. Only missing or changed files are copied."
   );

   if (deploy_directory.empty())
   {
      drawHint("Set the deploy folder in Settings first.");
   }
   else
   {
      drawHint(std::format("{} to {}", _session.gameExecutable(), deploy_directory.string()));
   }

   const auto can_deploy =
      !_session.isBusy() && _session.hasRepository() && !_session.gameExecutable().empty() && !deploy_directory.empty();
   ImGui::BeginDisabled(!can_deploy);
   if (iconButton(Icon::folder_sync, "Deploy", ButtonRole::Primary))
   {
      _session.deploy();
   }
   ImGui::EndDisabled();
}

void ReleasePlugin::drawPackageSection()
{
   ImGui::SeparatorText("Package Release");

   if (!_session.hasRepository())
   {
      drawHint("Set the engine repository in Settings first.");
   }
   else
   {
      drawHint(
         std::format(
            "Builds the shipping game, without the development instrumentation and with its data packed into data.pak, "
            "and collects it in {}.",
            windowsReleaseDirectory(_session.settings()._repository_directory).string()
         )
      );
   }

   ImGui::BeginDisabled(_session.isBusy() || !_session.hasRepository());
   if (iconButton(Icon::package, "Package Release"))
   {
      _session.packageRelease();
   }
   ImGui::EndDisabled();
}
