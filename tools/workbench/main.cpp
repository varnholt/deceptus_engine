#include <algorithm>
#include <iostream>
#include <string>

#include "imgui.h"

#include "commandline.h"
#include "plugins.h"
#include "toolwindow.h"

namespace
{
// a plugin's own arguments start after `workbench <command name>`
constexpr auto first_plugin_argument_index = 2;
constexpr auto exit_code_unknown_plugin = 1;
constexpr auto exit_code_window_failed = 1;

using Plugins = std::vector<std::unique_ptr<WorkbenchPlugin>>;

void printUsage(const Plugins& plugins)
{
   std::cout << "usage: workbench                        opens the workbench window\n"
                "       workbench <tool> [arguments]     runs a tool without a window\n"
                "       workbench <tool> --help          shows a tool's arguments\n"
                "\n"
                "tools:\n";

   for (const auto& plugin : plugins)
   {
      std::cout << "  " << plugin->commandName() << "\n";
   }
}

void drawWorkbench(const Plugins& plugins)
{
   const auto* viewport = ImGui::GetMainViewport();
   ImGui::SetNextWindowPos(viewport->WorkPos);
   ImGui::SetNextWindowSize(viewport->WorkSize);
   ImGui::Begin("workbench", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);

   if (ImGui::BeginTabBar("plugins"))
   {
      for (const auto& plugin : plugins)
      {
         const std::string title{plugin->title()};
         if (ImGui::BeginTabItem(title.c_str()))
         {
            plugin->drawUi();
            ImGui::EndTabItem();
         }
      }
      ImGui::EndTabBar();
   }

   ImGui::End();
}
}  // namespace

int main(int argument_count, char* arguments[])
{
   const auto plugins = createPlugins();

   if (argument_count < first_plugin_argument_index)
   {
      return runToolWindow("workbench", [&plugins]() { drawWorkbench(plugins); }) ? 0 : exit_code_window_failed;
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
