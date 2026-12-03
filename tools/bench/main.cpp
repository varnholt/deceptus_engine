#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <iostream>
#include <string>

#include "imgui.h"

#include <SFML/System/Clock.hpp>
#include <SFML/Window/Window.hpp>

#include "appearance.h"
#include "commandline.h"
#include "consolewindow.h"
#include "gametoolbar.h"
#include "icons.h"
#include "outputpanel.h"
#include "plugins.h"
#include "settingsdirectory.h"
#include "steamdeck.h"
#include "theme.h"
#include "toolname.h"
#include "toolwindow.h"
#include "widgets.h"

namespace
{
// a plugin's own arguments start after `<tool name> <command name>`
constexpr auto first_plugin_argument_index = 2;
constexpr auto exit_code_unknown_plugin = 1;
constexpr auto exit_code_window_failed = 1;

using Plugins = std::vector<std::unique_ptr<Plugin>>;

void printUsage(const Plugins& plugins)
{
   std::cout << std::format(
      "{0}\n"
      "\n"
      "usage: {1}                        opens the window\n"
      "       {1} <tool> [arguments]     runs a tool without a window\n"
      "       {1} <tool> --help          shows a tool's arguments\n"
      "\n"
      "tools:\n",
      tool_title,
      tool_name
   );

   for (const auto& plugin : plugins)
   {
      std::cout << "  " << plugin->commandName() << "\n";
   }
}

/// \brief the tool window: the game toolbar on top, plugins grouped by category on the left,
///        the selected one on the right with the output below it
class MainWindow
{
public:
   MainWindow(const Plugins& plugins, GameSession& game_session, OutputLog& output)
       : _plugins(plugins), _game_session(game_session), _output(output)
   {
      _settings_index = findPlugin(settings_command);
      _selected_index = findPlugin(first_page_command);
   }

   void prepareContext(sf::Window& window)
   {
      _window_handle = window.getNativeHandle();
      _appearance = loadAppearance();
      applyAppearance();
      loadToolFonts();
   }

   void draw()
   {
      followSystemAppearance();

      // the game runs on whatever page is open, so its output is collected every frame
      _game_session.update();
      handleGameShortcuts(_game_session);

      const auto* viewport = ImGui::GetMainViewport();
      ImGui::SetNextWindowPos(viewport->WorkPos);
      ImGui::SetNextWindowSize(viewport->WorkSize);
      ImGui::Begin(tool_name, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);

      drawToolbar();
      drawNavigation();
      ImGui::SameLine();
      drawPageAndOutput();

      ImGui::End();
   }

private:
   [[nodiscard]] std::size_t findPlugin(std::string_view command_name) const
   {
      const auto plugin =
         std::ranges::find_if(_plugins, [command_name](const auto& candidate) { return candidate->commandName() == command_name; });
      return (plugin != _plugins.end()) ? static_cast<std::size_t>(plugin - _plugins.begin()) : 0u;
   }

   void drawToolbar()
   {
      ImGui::BeginChild("toolbar", {0.0f, ImGui::GetFrameHeightWithSpacing() + toolbar_padding}, ImGuiChildFlags_AlwaysUseWindowPadding);
      if (drawGameToolbar(_game_session)._is_output_requested)
      {
         _output_panel.open();
      }
      ImGui::EndChild();
      ImGui::Separator();
   }

   void drawPageAndOutput()
   {
      ImGui::BeginGroup();
      ImGui::BeginChild("page area", {0.0f, -_output_panel.height()});
      drawSelectedPlugin();
      ImGui::EndChild();
      _output_panel.draw(_output);
      ImGui::EndGroup();
   }

   void drawNavigation()
   {
      ImGui::BeginChild("navigation", {navigation_width, 0.0f}, ImGuiChildFlags_AlwaysUseWindowPadding);

      std::string_view current_category;
      for (auto plugin_index = 0u; plugin_index < _plugins.size(); plugin_index++)
      {
         const auto& plugin = _plugins[plugin_index];
         if (!plugin->isListedInNavigation())
         {
            continue;
         }

         if (plugin->category() != current_category)
         {
            current_category = plugin->category();
            drawCategoryHeading(current_category, plugin_index == 0);
         }

         const auto is_selected = (plugin_index == _selected_index);
         const auto selectable_id = "##" + std::string{plugin->commandName()};
         if (ImGui::Selectable(selectable_id.c_str(), is_selected, ImGuiSelectableFlags_None, {0.0f, navigation_item_height}))
         {
            _selected_index = plugin_index;
         }

         drawNavigationLabel(*plugin, is_selected);
      }

      // the settings and the appearance switch sit at the bottom of the navigation, below however
      // many plugins there are
      const auto switch_top = ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - ImGui::GetFrameHeight();
      ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), switch_top));
      if (iconOnlyButton("settings", Icon::settings, "Settings", _selected_index == _settings_index))
      {
         _selected_index = _settings_index;
      }
      ImGui::SameLine(0.0f, settings_spacing);
      drawAppearanceSwitch();

      ImGui::EndChild();
   }

   void drawAppearanceSwitch()
   {
      struct AppearanceOption
      {
         Appearance _appearance;
         char16_t _icon;
         const char* _identifier;
         const char* _tooltip;
      };

      constexpr std::array<AppearanceOption, 3> options{{
         {Appearance::Light, Icon::light_mode, "light_mode", "Light"},
         {Appearance::Dark, Icon::dark_mode, "dark_mode", "Dark"},
         {Appearance::System, Icon::system_mode, "system_mode", "Match System"},
      }};

      for (const auto& option : options)
      {
         if (option._appearance != options.front()._appearance)
         {
            ImGui::SameLine();
         }

         if (iconOnlyButton(option._identifier, option._icon, option._tooltip, _appearance == option._appearance))
         {
            _appearance = option._appearance;
            saveAppearance(_appearance);
            applyAppearance();
         }
      }
   }

   void applyAppearance()
   {
      _is_dark = (_appearance == Appearance::System) ? isSystemInDarkMode() : (_appearance == Appearance::Dark);
      applyToolStyle(_is_dark);
      setTitleBarDark(_window_handle, _is_dark);
   }

   /// windows announces a colour change only through a window message sfml does not pass on, so
   /// the setting is read again every so often instead
   void followSystemAppearance()
   {
      if ((_appearance != Appearance::System) || (_system_check_clock.getElapsedTime() < system_check_interval))
      {
         return;
      }

      _system_check_clock.restart();
      if (isSystemInDarkMode() != _is_dark)
      {
         applyAppearance();
      }
   }

   /// draws icon and title over the selectable just submitted, so the icon gets a column of its own
   void drawNavigationLabel(const Plugin& plugin, bool is_selected) const
   {
      auto* draw_list = ImGui::GetWindowDrawList();
      const auto item_min = ImGui::GetItemRectMin();
      const auto item_height = ImGui::GetItemRectSize().y;
      const auto text_colour = ImGui::GetColorU32(ImGuiCol_Text);

      if (toolFonts()._icon != nullptr)
      {
         const auto icon_size = toolFonts()._icon->FontSize;
         const auto icon_colour = is_selected ? text_colour : ImGui::GetColorU32(ImGuiCol_Text, unselected_icon_alpha);
         const ImVec2 icon_position{item_min.x + navigation_icon_indent, item_min.y + ((item_height - icon_size) / 2.0f)};
         draw_list->AddText(toolFonts()._icon, icon_size, icon_position, icon_colour, iconText(plugin.icon()).c_str());
      }

      const auto title_size = ImGui::GetFontSize();
      const ImVec2 title_position{item_min.x + navigation_title_indent, item_min.y + ((item_height - title_size) / 2.0f)};
      draw_list->AddText(title_position, text_colour, std::string{plugin.title()}.c_str());
   }

   static void drawCategoryHeading(std::string_view category, bool is_first)
   {
      if (!is_first)
      {
         ImGui::Dummy({0.0f, category_spacing});
      }

      std::string heading{category};
      std::ranges::transform(heading, heading.begin(), [](auto character) { return static_cast<char>(std::toupper(character)); });
      ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
      ImGui::TextUnformatted(heading.c_str());
      ImGui::PopStyleColor();
   }

   void drawSelectedPlugin()
   {
      const auto& plugin = _plugins[_selected_index];

      ImGui::BeginGroup();

      if (toolFonts()._heading_icon != nullptr)
      {
         ImGui::PushFont(toolFonts()._heading_icon);
         ImGui::TextUnformatted(iconText(plugin->icon()).c_str());
         ImGui::PopFont();
         ImGui::SameLine(0.0f, heading_icon_spacing);
      }

      ImGui::PushFont(toolFonts()._heading);
      ImGui::TextUnformatted(std::string{plugin->title()}.c_str());
      ImGui::PopFont();

      ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
      ImGui::TextWrapped("%s", std::string{plugin->description()}.c_str());
      ImGui::PopStyleColor();

      ImGui::Separator();
      ImGui::Dummy({0.0f, heading_spacing});

      // each plugin gets its own id scope, so equally named widgets of two plugins never collide
      ImGui::PushID(static_cast<int>(_selected_index));
      ImGui::BeginChild("page", {0.0f, 0.0f}, ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
      plugin->drawUi();
      ImGui::EndChild();
      ImGui::PopID();

      ImGui::EndGroup();
   }

   static constexpr auto settings_command = "settings";
   static constexpr auto first_page_command = "play";

   static constexpr auto navigation_width = 230.0f;
   static constexpr auto toolbar_padding = 8.0f;
   static constexpr auto settings_spacing = 16.0f;
   static constexpr auto navigation_item_height = 30.0f;
   static constexpr auto navigation_icon_indent = 6.0f;
   static constexpr auto navigation_title_indent = 34.0f;
   static constexpr auto heading_icon_spacing = 12.0f;
   static constexpr auto unselected_icon_alpha = 0.6f;
   static constexpr auto category_spacing = 10.0f;
   static constexpr auto heading_spacing = 4.0f;

   static constexpr auto system_check_interval = sf::seconds(1.0f);

   const Plugins& _plugins;
   GameSession& _game_session;
   OutputLog& _output;
   OutputPanel _output_panel;
   std::size_t _settings_index = 0;
   std::size_t _selected_index = 0;
   Appearance _appearance = Appearance::System;
   bool _is_dark = true;
   sf::WindowHandle _window_handle{};
   sf::Clock _system_check_clock;
};
}  // namespace

int main(int argument_count, char* arguments[])
{
   // ssh runs the tool to answer its password prompt when the tool logs in to a steam deck with a password
   if (const auto password = requestedSshPassword(); password.has_value())
   {
      std::cout << *password << "\n";
      return 0;
   }

   adoptPreviousSettings();

   OutputLog output;
   GameSession game_session(output);
   const auto plugins = createPlugins({._game_session = game_session, ._output = output});

   if (argument_count < first_plugin_argument_index)
   {
      closeOwnConsole();
      MainWindow window(plugins, game_session, output);
      return runToolWindow(
                tool_title, [&window](sf::Window& native_window) { window.prepareContext(native_window); }, [&window]() { window.draw(); }
             )
                ? 0
                : exit_code_window_failed;
   }

   const std::string command_name = arguments[1];
   const auto plugin = std::ranges::find_if(plugins, [&](const auto& candidate) { return candidate->commandName() == command_name; });

   if (plugin == plugins.end())
   {
      printUsage(plugins);
      return ((command_name == "--help") || (command_name == "-h")) ? 0 : exit_code_unknown_plugin;
   }

   const CommandLine command_line(argument_count, arguments, first_plugin_argument_index);
   if (command_line.hasOption("help", "h"))
   {
      (*plugin)->printUsage();
      return 0;
   }

   return (*plugin)->runCommandLine(command_line);
}
