#include "settingsplugin.h"

#include <format>

#include "imgui.h"

#include "executablefile.h"
#include "icons.h"
#include "pathinput.h"
#include "platformcommands.h"
#include "theme.h"
#include "toolname.h"

namespace
{
constexpr auto page_width = 640.0f;
}  // namespace

SettingsPlugin::SettingsPlugin(GameSession& session)
    : _session(session),
      _repository_text(session.settings()._repository_directory.string()),
      _deploy_directory_text(session.settings()._deploy_directory.string()),
      _emulator_executable_text(session.settings()._emulator_executable.string()),
      _tiled_executable_text(session.settings()._tiled_executable.string())
{
}

std::string_view SettingsPlugin::commandName() const
{
   return "settings";
}

std::string_view SettingsPlugin::title() const
{
   return "Settings";
}

std::string_view SettingsPlugin::category() const
{
   return tool_name;
}

std::string_view SettingsPlugin::description() const
{
   return "The paths kept between sessions.";
}

char16_t SettingsPlugin::icon() const
{
   return Icon::settings;
}

bool SettingsPlugin::isListedInNavigation() const
{
   return false;
}

void SettingsPlugin::drawUi()
{
   ImGui::BeginChild("settings", {page_width, 0.0f});
   drawRepositorySection();
   drawGameSection();
   drawTiledSection();
   drawSwitchSection();
   ImGui::EndChild();
}

void SettingsPlugin::drawRepositorySection()
{
   ImGui::SeparatorText("Engine Repository");
   if (inputPath("Repository", _repository_text, {._purpose = FilePicker::Purpose::Folder}))
   {
      _session.settings()._repository_directory = std::filesystem::path(_repository_text);
      if (_session.hasRepository())
      {
         _session.saveSettings();
      }
   }

   if (!_session.hasRepository())
   {
      ImGui::PushStyleColor(ImGuiCol_Text, errorTextColour());
      ImGui::TextWrapped("Not the engine repository: it needs a CMakeLists.txt and a data directory.");
      ImGui::PopStyleColor();
   }
   drawHint("The checkout the platforms are built from. Defaults to the one this tool runs from.");
}

void SettingsPlugin::drawGameSection()
{
   const auto native_platform_name = platformName(nativePlatform());
   ImGui::SeparatorText(std::format("{} Game", native_platform_name).c_str());
   inputPath("Executable", _session.gameExecutable(), {._extensions = executableFileExtensions()});
   drawHint(
      std::format(
         "What Play starts on {0}. A {0} build or a deploy points it at its result; it is not kept between sessions.", native_platform_name
      )
   );

   if (inputPath("Deploy folder", _deploy_directory_text, {._purpose = FilePicker::Purpose::Folder}))
   {
      _session.settings()._deploy_directory = std::filesystem::path(_deploy_directory_text);
      _session.saveSettings();
   }
   drawHint("The folder the game is run from, which Release > Deploy copies into.");
}

void SettingsPlugin::drawSwitchSection()
{
   ImGui::SeparatorText("Switch");
   if (inputPath("Emulator", _emulator_executable_text, {._extensions = executableFileExtensions()}))
   {
      _session.settings()._emulator_executable = std::filesystem::path(_emulator_executable_text);
      _session.saveSettings();
   }
   drawHint("Ryujinx, which runs the Switch build.");
}

void SettingsPlugin::drawTiledSection()
{
   ImGui::SeparatorText("Tiled");
   if (inputPath("Tiled", _tiled_executable_text, {._extensions = executableFileExtensions()}))
   {
      _session.settings()._tiled_executable = std::filesystem::path(_tiled_executable_text);
      _session.saveSettings();
   }

   const auto tiled_executable = _session.tiledExecutable();
   if (!tiled_executable.has_value())
   {
      ImGui::PushStyleColor(ImGuiCol_Text, errorTextColour());
      ImGui::TextWrapped("Tiled was not found: set its program here, or install it in its usual place.");
      ImGui::PopStyleColor();
   }
   else if (_tiled_executable_text.empty())
   {
      drawHint(std::format("Found {}.", tiled_executable->string()));
   }

   drawHint(
      "The Tiled program, which opens maps from the toolbar and from Level Checks. When empty, the one installed in its "
      "usual place: Program Files or AppData's Programs folder on Windows, the PATH elsewhere, and the Applications "
      "folder on macOS."
   );
}
