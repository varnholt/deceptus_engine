#pragma once

#include <SFML/Window/Window.hpp>

/// \brief gives the window the workbench's own icon in its title bar, task switcher and dock
///
/// on windows the executable's icon resource only reaches the explorer and the taskbar button, and a
/// window keeps the default icon of its window class until it is told otherwise; it then gets the
/// resource's hand-drawn small sizes. elsewhere sfml hands the system the largest size, which it scales
void applyApplicationIcon(sf::Window& window);
