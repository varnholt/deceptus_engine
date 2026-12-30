#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "childprocess.h"

/// \brief a platform the game is built for and started on from the tool
enum class Platform
{
   Windows,      //!< built with the local cmake and visual studio on windows, started directly
   Linux,        //!< built with the local cmake on linux; on windows built and run in a docker container shown through wslg
   MacOS,        //!< built with the local cmake on macos, started directly
   WebAssembly,  //!< built in the emscripten container, served locally and opened in the browser
   Switch,       //!< built in the devkitpro container, started in the ryujinx emulator
};

/// \brief the platform of the system the tool runs on, whose game is built with the local cmake
[[nodiscard]] Platform nativePlatform();

/// \brief the platforms the tool builds and starts on this system, the native one first
[[nodiscard]] std::span<const Platform> availablePlatforms();

/// \brief one program run while building or starting the game
struct PlatformCommand
{
   ChildProcess::StartParameters _start;
   std::optional<std::string> _container_name;  //!< the docker container the command runs, removed when it is stopped
   std::string _failure_reason;                 //!< what it means when this command fails, empty when only its output tells
};

/// \brief what starting a platform needs besides the repository
struct StartContext
{
   std::filesystem::path _repository_directory;
   std::filesystem::path _native_executable;          //!< the game the native platform starts
   std::filesystem::path _emulator_executable;        //!< ryujinx, which runs the switch build
   std::filesystem::path _launch_configuration_file;  //!< the launch configuration of this run
};

[[nodiscard]] std::string_view platformName(Platform platform);
[[nodiscard]] char16_t platformIcon(Platform platform);

/// \brief the commands that build the game for a platform from the repository, run one after another
[[nodiscard]] std::vector<PlatformCommand> buildCommands(Platform platform, const std::filesystem::path& repository_directory);

/// \brief the commands that start the platform's build, the game last
/// \return the commands, or why the platform cannot be started yet, e.g. because it is not built
[[nodiscard]] std::expected<std::vector<PlatformCommand>, std::string> startCommands(Platform platform, const StartContext& context);

/// \brief the native build's executable in the repository, where buildCommands() puts it
[[nodiscard]] std::filesystem::path nativeBuildExecutable(const std::filesystem::path& repository_directory);

/// \brief the commands that build the shipping native game, without the development instrumentation
///        and with the data packed into one archive
[[nodiscard]] std::vector<PlatformCommand> releaseBuildCommands(const std::filesystem::path& repository_directory);

/// \brief what a player gets of the shipping native build: the executable and the data archive
[[nodiscard]] std::vector<std::filesystem::path> releaseFiles(const std::filesystem::path& repository_directory);

/// \brief where the shipping native build is collected, `release/<platform>`, which Package Release fills
[[nodiscard]] std::filesystem::path releaseDirectory(const std::filesystem::path& repository_directory);

/// \brief the page the web assembly build is served at once it has been started
[[nodiscard]] std::string_view webAssemblyAddress();

/// \brief the command that removes a docker container, for stopping a command that runs one
[[nodiscard]] PlatformCommand removeContainerCommand(const std::string& container_name);

/// \brief whether a directory looks like the engine repository: a CMakeLists.txt and a data directory
[[nodiscard]] bool isRepositoryDirectory(const std::filesystem::path& directory);
