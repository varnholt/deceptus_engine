#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

/// \brief how the game of the workbench's own system is built with the local cmake; each system's
///        source file (nativebuild_windows.cpp, nativebuild_linux.cpp, nativebuild_macos.cpp) gives
///        its own, together with nativePlatform() and availablePlatforms()
struct NativeBuildLayout
{
   std::string_view _development_build_directory;   //!< below the repository
   std::string_view _release_build_directory;       //!< the shipping build's, below the repository
   std::vector<std::string> _configure_options;     //!< added to every configure, e.g. the build type
   std::filesystem::path _game_in_build_directory;  //!< where the build puts the game, relative to its build directory
};

/// \brief the cmake target of the game, which is also the name of its executable
inline constexpr std::string_view game_target_name = "deceptus";

[[nodiscard]] NativeBuildLayout nativeBuildLayout();

/// \brief the cmake that builds the native game
[[nodiscard]] std::filesystem::path findCmake();
