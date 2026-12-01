#include <algorithm>
#include <array>
#include <cctype>
#include <iostream>
#include <string>

#include "imgui.h"

#include <SFML/System/Clock.hpp>
#include <SFML/Window/Window.hpp>

#include "appearance.h"
#include "commandline.h"
#include "icons.h"
#include "plugins.h"
#include "theme.h"
#include "toolwindow.h"
#include "widgets.h"

namespace
{
// the name people see; the executable, the command and the code stay "workbench", so renaming
// the product means changing only this line
constexpr auto application_name = "Deceptus Workbench";

// a plugin's own arguments start after `workbench <command name>`
constexpr auto first_plugin_argument_index = 2;
constexpr auto exit_code_unknown_plugin = 1;
constexpr auto exit_code_window_failed = 1;

using Plugins = std::vector<std::unique_ptr<WorkbenchPlugin>>;

void printUsage(const Plugins& plugins)
{
   std::cout << application_name << "\n"
             << "\n"
                "usage: workbench                        opens the workbench window\n"
                "       workbench <tool> [arguments]     runs a tool without a window\n"
                "       workbench <tool> --help          shows a tool's arguments\n"
                "\n"
                "tools:\n";

   for (const auto& plugin : plugins)
   {
      std::cout << "  " << plugin->commandName() << "\n";
   }
}

/// \brief the workbench window: plugins grouped by category on the left, the selected one on the right
class WorkbenchWindow
{
public:
   explicit WorkbenchWindow(const Plugins& plugins) : _plugins(plugins)
   {
   }

   void prepareContext(sf::Window& window)
   {
      _window_handle = window.getNativeHandle();
      _appearance = loadAppearance();
      applyAppearance();
      loadWorkbenchFonts();
   }

   void draw()
   {
      followSystemAppearance();

      const auto* viewport = ImGui::GetMainViewport();
      ImGui::SetNextWindowPos(viewport->WorkPos);
      ImGui::SetNextWindowSize(viewport->WorkSize);
      ImGui::Begin("workbench", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);

      drawNavigation();
      ImGui::SameLine();
      drawSelectedPlugin();

      ImGui::End();
   }

private:
   void drawNavigation()
   {
      ImGui::BeginChild("navigation", {navigation_width, 0.0f}, ImGuiChildFlags_AlwaysUseWindowPadding);

      std::string_view current_category;
      for (auto plugin_index = 0u; plugin_index < _plugins.size(); plugin_index++)
      {
         const auto& plugin = _plugins[plugin_index];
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

      // the appearance switch sits at the bottom of the navigation, below however many plugins there are
      const auto switch_top = ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - ImGui::GetFrameHeight();
      ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), switch_top));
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
      applyWorkbenchStyle(_is_dark);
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
   void drawNavigationLabel(const WorkbenchPlugin& plugin, bool is_selected) const
   {
      auto* draw_list = ImGui::GetWindowDrawList();
      const auto item_min = ImGui::GetItemRectMin();
      const auto item_height = ImGui::GetItemRectSize().y;
      const auto text_colour = ImGui::GetColorU32(ImGuiCol_Text);

      if (workbenchFonts()._icon != nullptr)
      {
         const auto icon_size = workbenchFonts()._icon->FontSize;
         const auto icon_colour = is_selected ? text_colour : ImGui::GetColorU32(ImGuiCol_Text, unselected_icon_alpha);
         const ImVec2 icon_position{item_min.x + navigation_icon_indent, item_min.y + ((item_height - icon_size) / 2.0f)};
         draw_list->AddText(workbenchFonts()._icon, icon_size, icon_position, icon_colour, iconText(plugin.icon()).c_str());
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

      if (workbenchFonts()._heading_icon != nullptr)
      {
         ImGui::PushFont(workbenchFonts()._heading_icon);
         ImGui::TextUnformatted(iconText(plugin->icon()).c_str());
         ImGui::PopFont();
         ImGui::SameLine(0.0f, heading_icon_spacing);
      }

      ImGui::PushFont(workbenchFonts()._heading);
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

   static constexpr auto navigation_width = 230.0f;
   static constexpr auto navigation_item_height = 30.0f;
   static constexpr auto navigation_icon_indent = 6.0f;
   static constexpr auto navigation_title_indent = 34.0f;
   static constexpr auto heading_icon_spacing = 12.0f;
   static constexpr auto unselected_icon_alpha = 0.6f;
   static constexpr auto category_spacing = 10.0f;
   static constexpr auto heading_spacing = 4.0f;

   static constexpr auto system_check_interval = sf::seconds(1.0f);

   const Plugins& _plugins;
   std::size_t _selected_index = 0;
   Appearance _appearance = Appearance::System;
   bool _is_dark = true;
   sf::WindowHandle _window_handle{};
   sf::Clock _system_check_clock;
};
}  // namespace

int main(int argument_count, char* arguments[])
{
   const auto plugins = createPlugins();

   if (argument_count < first_plugin_argument_index)
   {
      WorkbenchWindow window(plugins);
      return runToolWindow(
                application_name,
                [&window](sf::Window& native_window) { window.prepareContext(native_window); },
                [&window]() { window.draw(); }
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
