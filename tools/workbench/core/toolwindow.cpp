#include "toolwindow.h"

#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/System/Clock.hpp>
#include <SFML/Window/Event.hpp>

#include "imgui-SFML.h"
#include "imgui.h"

#include "theme.h"
#include "windowicon.h"

namespace
{
constexpr auto initial_window_width = 1280u;
constexpr auto initial_window_height = 800u;
}  // namespace

bool runToolWindow(
   const std::string& title,
   const std::function<void(sf::Window&)>& prepare_context,
   const std::function<void()>& draw_frame
)
{
   sf::RenderWindow window(sf::VideoMode({initial_window_width, initial_window_height}), title);
   window.setVerticalSyncEnabled(true);
   applyApplicationIcon(window.getNativeHandle());

   if (!ImGui::SFML::Init(window))
   {
      return false;
   }

   // the tools keep no layout state worth restoring, so imgui should not litter the working
   // directory with an imgui.ini
   ImGui::GetIO().IniFilename = nullptr;

   prepare_context(window);
   if (!ImGui::SFML::UpdateFontTexture())
   {
      return false;
   }

   sf::Clock frame_clock;
   while (window.isOpen())
   {
      while (const auto event = window.pollEvent())
      {
         ImGui::SFML::ProcessEvent(window, *event);

         if (event->is<sf::Event::Closed>())
         {
            window.close();
         }
      }

      // a page may have asked for characters the atlas lacks, which can only be added between frames
      if (rebuildFontsWithRequestedGlyphs() && !ImGui::SFML::UpdateFontTexture())
      {
         ImGui::SFML::Shutdown();
         return false;
      }

      ImGui::SFML::Update(window, frame_clock.restart());
      draw_frame();

      window.clear();
      ImGui::SFML::Render(window);
      window.display();
   }

   ImGui::SFML::Shutdown();
   return true;
}
