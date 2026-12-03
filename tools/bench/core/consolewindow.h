#pragma once

/// \brief hides the console window that windows opened only for the tool
///
/// the tool is a console program, so its command lines print into the terminal they are run from.
/// started without a terminal, from the explorer or a shortcut, it gets a console of its own, which
/// would only stand empty next to the window; that one is closed. a console the tool shares with a
/// terminal stays. elsewhere than on windows a program gets no console of its own, so nothing happens.
void closeOwnConsole();
