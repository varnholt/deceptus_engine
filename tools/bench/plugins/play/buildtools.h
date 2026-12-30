#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "platformcommands.h"

/// \brief the programs that build and start the game on every platform: where they are, and how the
///        missing ones are installed
///
/// buildtools_windows.cpp finds them wherever they are installed and installs what is missing with
/// winget; on linux and macos (buildtools_posix.cpp) the system's package manager provides them

/// \brief a program a platform needs and this system lacks
struct MissingBuildTool
{
   std::string _name;             //!< what it is, e.g. "Git"
   std::string _hint;             //!< what installing it means for the user: size, place and rights
   std::string _license_address;  //!< the terms the user accepts by installing it
   std::string _next_step;        //!< what the user has to do once it is installed, empty when it is ready to use
   PlatformCommand _install_command;
};

/// \brief what a platform's tools are needed for
enum class ToolPurpose
{
   Build,
   Start,
};

/// \brief the tools to install before the platform's game can be built or started, empty when all are there
/// \param repository_directory the tools go into build_tools below it, as far as their installers allow
[[nodiscard]] std::vector<MissingBuildTool>
findMissingBuildTools(Platform platform, ToolPurpose purpose, const std::filesystem::path& repository_directory);

/// \brief a tool such as "docker" by its name, or its full path when it is installed but not on the PATH
[[nodiscard]] std::filesystem::path findBuildTool(std::string_view name, const std::filesystem::path& repository_directory);

/// \brief the variables a command needs so that it finds build tools which are not on the PATH
[[nodiscard]] std::map<std::string, std::string> buildToolsEnvironment(const std::filesystem::path& repository_directory);

/// \brief the cmake that builds the native game
[[nodiscard]] std::filesystem::path findCmake();
