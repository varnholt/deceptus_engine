#pragma once

// the one place that says what the game is called. the windows resource file includes this header and
// the switch build reads the line below from CMakeLists.txt, so it has to stay a plain string macro.
// the folder for save files has its own name in gamepaths.cpp, so a new title does not lose any saves.
#define GAME_TITLE "Working Title"
