#include "sidebarlayout.h"

#include "imgui.h"

void drawSidebarLayout(
   float sidebar_width,
   float reserved_bottom_height,
   const std::function<void()>& draw_sidebar,
   const std::function<void()>& draw_main
)
{
   // imgui reads a negative child height as "all but this much"
   const auto child_height = -reserved_bottom_height;

   ImGui::BeginChild("sidebar", {sidebar_width, child_height});
   draw_sidebar();
   ImGui::EndChild();

   ImGui::SameLine();

   ImGui::BeginChild("main", {0.0f, child_height}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
   draw_main();
   ImGui::EndChild();
}
