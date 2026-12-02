#pragma once

#include <SFML/Window/WindowHandle.hpp>

/// \brief the colour scheme the user picked
enum class Appearance
{
   Light,
   Dark,
   System,  //!< follows the operating system's app colour setting
};

/// \brief whether the operating system asks apps for dark colours; true where it cannot be read
[[nodiscard]] bool isSystemInDarkMode();

/// \brief the appearance saved by saveAppearance(), or System when none was saved yet
[[nodiscard]] Appearance loadAppearance();

/// \brief remembers the appearance for the next start, in the user's local application data
void saveAppearance(Appearance appearance);

/// \brief switches the native window title bar between its light and dark look
///
/// only windows draws the title bar itself; elsewhere this does nothing
void setTitleBarDark(sf::WindowHandle window_handle, bool dark);
