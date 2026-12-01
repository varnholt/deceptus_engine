#pragma once

#include <filesystem>

/// \brief the paths the play page keeps between workbench sessions
struct PlaySettings
{
   std::filesystem::path _repository_directory;  //!< the engine repository the platforms are built from
   std::filesystem::path _emulator_executable;   //!< ryujinx, which runs the switch build
};

/// \brief the stored settings; a path that was never stored is empty
[[nodiscard]] PlaySettings loadPlaySettings();

/// \brief stores the settings; a failure only means the next session starts without them
void savePlaySettings(const PlaySettings& settings);
