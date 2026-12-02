#pragma once

#include <functional>

//! width of the settings column most plugins show left of their main view
constexpr auto default_sidebar_width = 360.0f;

/// \brief splits the available region into a settings column and a bordered main view
///
/// \param sidebar_width width of the left column in pixels
/// \param reserved_bottom_height height kept free below both, e.g. for a log
/// \param draw_sidebar draws the settings column
/// \param draw_main draws the main view, which scrolls in both directions
void drawSidebarLayout(
   float sidebar_width,
   float reserved_bottom_height,
   const std::function<void()>& draw_sidebar,
   const std::function<void()>& draw_main
);
