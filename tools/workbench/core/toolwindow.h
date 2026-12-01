#pragma once

#include <functional>
#include <string>

/// \brief opens a window and draws one imgui frame per display refresh until it is closed
///
/// \param title window title
/// \param draw_frame called once per frame between imgui's new frame and render; it lays out
///                   the whole tool, typically one window filling the viewport
/// \return false when the window or imgui could not be initialised
bool runToolWindow(const std::string& title, const std::function<void()>& draw_frame);
