#pragma once

#include <SFML/Window/WindowHandle.hpp>

/// \brief gives the window the workbench's own icon in its title bar and the alt+tab list
///
/// the executable's icon resource only reaches the explorer and the taskbar button; a window keeps
/// the default icon of its window class until it is told otherwise. does nothing outside windows
void applyApplicationIcon(sf::WindowHandle window_handle);
