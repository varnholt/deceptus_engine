#include "platformcommands.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <format>
#include <utility>

#include "icons.h"
#include "launchsetup.h"

namespace
{
// the windows build gets a directory of its own, so it never shares a cmake cache with an ide's build
constexpr auto windows_build_directory = "build_windows";
constexpr auto windows_build_configuration = "Release";
constexpr auto game_target = "deceptus";

// the shipping build has a directory of its own, as its cmake options differ from the development build's
constexpr auto windows_release_build_directory = "build_release";
constexpr auto windows_release_directory = "release/windows";
constexpr auto shipping_option = "-DDECEPTUS_DEVELOPMENT_MODE=OFF";
constexpr auto data_archive = "data.pak";

// the image docker_interactive.bat builds from docker/Dockerfile.dev, with the game's linux libraries
constexpr auto linux_image = "deceptus-engine-dev";
constexpr auto linux_build_directory = "build_linux";

constexpr auto web_assembly_image = "emscripten/emsdk";
constexpr auto web_assembly_build_directory = "build_wasm";
constexpr auto web_assembly_page = "deceptus.html";

// the port lab/wasm_browser_test/serve.py listens on
constexpr auto web_assembly_address = "http://localhost:9080/deceptus.html";

// pinned like build_switch.bat and .github/workflows/switch.yml, which name the same tag
constexpr auto switch_image = "devkitpro/devkita64:20260219";
constexpr auto switch_build_directory = "build_switch_engine";
constexpr auto switch_program = "deceptus.nro";

constexpr auto container_workspace = "/workspace";
constexpr auto container_launch_configuration = "/tmp/launch_configuration.json";

/// \brief the cmake visual studio ships, newest version first, or the one on the PATH when there is none
///
/// a cmake on the PATH can be older than the installed visual studio and then finds no generator for it
std::filesystem::path findCmake()
{
   const auto* program_files = std::getenv("ProgramFiles");
   if (program_files == nullptr)
   {
      return "cmake";
   }

   // installations are laid out as <version>/<edition>, e.g. 18/Community. up to 2022 the version
   // directory was named by year, since visual studio 2026 by major version, which makes every
   // short name newer than every year
   struct Candidate
   {
      bool _is_named_by_major_version = false;
      int _version = 0;
      std::filesystem::path _cmake;
   };

   std::vector<Candidate> candidates;
   std::error_code error;
   for (const auto& version : std::filesystem::directory_iterator(std::filesystem::path(program_files) / "Microsoft Visual Studio", error))
   {
      for (const auto& edition : std::filesystem::directory_iterator(version.path(), error))
      {
         const auto cmake = edition.path() / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe";
         const auto version_name = version.path().filename().string();
         const auto version_number = std::atoi(version_name.c_str());
         if ((version_number > 0) && std::filesystem::is_regular_file(cmake, error))
         {
            candidates.push_back({._is_named_by_major_version = (version_name.size() <= 2), ._version = version_number, ._cmake = cmake});
         }
      }
   }

   if (candidates.empty())
   {
      return "cmake";
   }

   const auto newest = std::ranges::max(
      candidates, {}, [](const Candidate& candidate) { return std::pair{candidate._is_named_by_major_version, candidate._version}; }
   );
   return newest._cmake;
}

PlatformCommand
localCommand(std::filesystem::path executable, std::vector<std::string> arguments, const std::filesystem::path& working_directory)
{
   return {._start = {._executable = std::move(executable), ._arguments = std::move(arguments), ._working_directory = working_directory}};
}

/// \brief `docker run` with the repository mounted as the container's working directory
PlatformCommand containerCommand(
   const std::filesystem::path& repository_directory,
   const std::string& container_name,
   std::vector<std::string> docker_options,
   std::string_view image,
   std::vector<std::string> container_command
)
{
   std::vector<std::string> arguments{
      "run",
      "--rm",
      "--name",
      container_name,
      "--volume",
      std::format("{}:{}", repository_directory.string(), container_workspace),
      "--workdir",
      container_workspace,
   };
   arguments.insert(arguments.end(), docker_options.begin(), docker_options.end());
   arguments.emplace_back(image);
   arguments.insert(arguments.end(), container_command.begin(), container_command.end());

   auto command = localCommand("docker", std::move(arguments), repository_directory);
   command._container_name = container_name;
   return command;
}

std::vector<PlatformCommand> windowsBuildCommands(
   const std::filesystem::path& repository_directory,
   const std::filesystem::path& build_directory,
   std::vector<std::string> configure_options
)
{
   const auto cmake = findCmake();
   std::vector<std::string> configure_arguments{"-S", repository_directory.string(), "-B", build_directory.string()};
   configure_arguments.insert(configure_arguments.end(), configure_options.begin(), configure_options.end());

   auto configure = localCommand(cmake, std::move(configure_arguments), repository_directory);
   auto build = localCommand(
      cmake,
      {"--build", build_directory.string(), "--config", windows_build_configuration, "--target", game_target, "--parallel"},
      repository_directory
   );

   // msbuild keeps worker nodes alive after a build, and they would hold the output pipe open
   // so the build would never be seen to end
   build._start._additional_environment = {{"MSBUILDDISABLENODEREUSE", "1"}};
   return {std::move(configure), std::move(build)};
}

std::string containerName(Platform platform, std::string_view purpose)
{
   std::string name{platformName(platform)};
   std::ranges::transform(name, name.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
   std::ranges::replace(name, ' ', '-');
   return std::format("workbench-{}-{}", name, purpose);
}

std::vector<std::string> wslgDisplayOptions()
{
   // docker desktop runs its containers in a wsl distribution, which exposes wslg's x11, wayland
   // and pulseaudio sockets under /run/desktop/mnt/host/wslg; windows then shows the game's window
   return {
      "--volume",
      "/run/desktop/mnt/host/wslg/.X11-unix:/tmp/.X11-unix",
      "--volume",
      "/run/desktop/mnt/host/wslg:/mnt/wslg",
      "--env",
      "DISPLAY=:0",
      "--env",
      "WAYLAND_DISPLAY=wayland-0",
      "--env",
      "XDG_RUNTIME_DIR=/mnt/wslg/runtime-dir",
      "--env",
      "PULSE_SERVER=/mnt/wslg/PulseServer",
   };
}

std::expected<void, std::string> requireFile(const std::filesystem::path& file, std::string_view hint)
{
   if (std::filesystem::is_regular_file(file))
   {
      return {};
   }

   return std::unexpected(std::format("{} does not exist. {}", file.string(), hint));
}

std::expected<PlatformCommand, std::string> windowsStartCommand(const StartContext& context)
{
   if (const auto found = requireFile(context._windows_executable, "Build it first or pick another executable."); !found)
   {
      return std::unexpected(found.error());
   }

   // a development build reads the loose data directory relative to its working directory, so a game
   // without data next to it runs in the repository
   const auto executable_directory = context._windows_executable.parent_path();
   const auto working_directory =
      std::filesystem::is_directory(executable_directory / "data") ? executable_directory : context._repository_directory;

   auto command = localCommand(context._windows_executable, {}, working_directory);
   command._start._additional_environment = {{launch_configuration_variable, context._launch_configuration_file.string()}};
   return command;
}

std::expected<PlatformCommand, std::string> linuxStartCommand(const StartContext& context)
{
   const auto game = context._repository_directory / linux_build_directory / game_target;
   if (const auto found = requireFile(game, "Build Linux first."); !found)
   {
      return std::unexpected(found.error());
   }

   auto options = wslgDisplayOptions();
   options.insert(
      options.end(),
      {
         "--volume",
         std::format("{}:{}:ro", context._launch_configuration_file.string(), container_launch_configuration),
         "--env",
         std::format("{}={}", launch_configuration_variable, container_launch_configuration),
      }
   );

   return containerCommand(
      context._repository_directory,
      containerName(Platform::Linux, "game"),
      std::move(options),
      linux_image,
      {std::format("./{}/{}", linux_build_directory, game_target)}
   );
}

std::expected<PlatformCommand, std::string> webAssemblyStartCommand(const StartContext& context)
{
   const auto page = context._repository_directory / web_assembly_build_directory / web_assembly_page;
   if (const auto found = requireFile(page, "Build WebAssembly first."); !found)
   {
      return std::unexpected(found.error());
   }

   const auto server_project = context._repository_directory / "lab" / "wasm_browser_test";
   auto command = localCommand(
      "uv", {"run", "--project", server_project.string(), "python", (server_project / "serve.py").string()}, context._repository_directory
   );

   // python buffers its output when it goes into a pipe, which would hold the server's lines back
   command._start._additional_environment = {{"PYTHONUNBUFFERED", "1"}};
   return command;
}

std::expected<PlatformCommand, std::string> switchStartCommand(const StartContext& context)
{
   if (const auto found = requireFile(context._emulator_executable, "Pick Ryujinx.exe under Switch emulator."); !found)
   {
      return std::unexpected(found.error());
   }

   const auto program = context._repository_directory / switch_build_directory / switch_program;
   if (const auto found = requireFile(program, "Build Switch first."); !found)
   {
      return std::unexpected(found.error());
   }

   return localCommand(context._emulator_executable, {program.string()}, context._emulator_executable.parent_path());
}
}  // namespace

std::string_view platformName(Platform platform)
{
   switch (platform)
   {
      case Platform::Windows:
         return "Windows";
      case Platform::Linux:
         return "Linux";
      case Platform::WebAssembly:
         return "WebAssembly";
      case Platform::Switch:
         return "Switch";
   }

   return {};
}

char16_t platformIcon(Platform platform)
{
   switch (platform)
   {
      case Platform::Windows:
         return Icon::desktop;
      case Platform::Linux:
         return Icon::terminal;
      case Platform::WebAssembly:
         return Icon::globe;
      case Platform::Switch:
         return Icon::game_controller;
   }

   return Icon::play;
}

std::vector<PlatformCommand> buildCommands(Platform platform, const std::filesystem::path& repository_directory)
{
   switch (platform)
   {
      case Platform::Windows:
      {
         return windowsBuildCommands(repository_directory, repository_directory / windows_build_directory, {});
      }
      case Platform::Linux:
      {
         // cached by docker after the first run, so it costs nothing while the dockerfile is unchanged
         auto image =
            localCommand("docker", {"build", "--tag", linux_image, "--file", "docker/Dockerfile.dev", "docker"}, repository_directory);
         auto build =
            containerCommand(repository_directory, containerName(platform, "build"), {}, linux_image, {"bash", "docker/build.sh"});
         return {std::move(image), std::move(build)};
      }
      case Platform::WebAssembly:
      {
         const auto script = std::format(
            "emcmake cmake -S . -B {0} -DCMAKE_BUILD_TYPE=Release && cmake --build {0} -j$(nproc)", web_assembly_build_directory
         );
         return {containerCommand(repository_directory, containerName(platform, "build"), {}, web_assembly_image, {"bash", "-c", script})};
      }
      case Platform::Switch:
      {
         return {containerCommand(
            repository_directory,
            containerName(platform, "build"),
            {},
            switch_image,
            {"bash", "docker/build_switch.sh", ".", switch_build_directory}
         )};
      }
   }

   return {};
}

std::expected<PlatformCommand, std::string> startCommand(Platform platform, const StartContext& context)
{
   switch (platform)
   {
      case Platform::Windows:
         return windowsStartCommand(context);
      case Platform::Linux:
         return linuxStartCommand(context);
      case Platform::WebAssembly:
         return webAssemblyStartCommand(context);
      case Platform::Switch:
         return switchStartCommand(context);
   }

   return std::unexpected("unknown platform");
}

std::filesystem::path windowsBuildExecutable(const std::filesystem::path& repository_directory)
{
   return repository_directory / windows_build_directory / windows_build_configuration / (std::string{game_target} + ".exe");
}

std::vector<PlatformCommand> windowsReleaseCommands(const std::filesystem::path& repository_directory)
{
   return windowsBuildCommands(repository_directory, repository_directory / windows_release_build_directory, {shipping_option});
}

std::vector<std::filesystem::path> windowsReleaseFiles(const std::filesystem::path& repository_directory)
{
   const auto build_directory = repository_directory / windows_release_build_directory;
   return {
      build_directory / windows_build_configuration / (std::string{game_target} + ".exe"),
      build_directory / data_archive,
   };
}

std::filesystem::path windowsReleaseDirectory(const std::filesystem::path& repository_directory)
{
   return repository_directory / windows_release_directory;
}

std::string_view webAssemblyAddress()
{
   return web_assembly_address;
}

PlatformCommand removeContainerCommand(const std::string& container_name)
{
   return localCommand("docker", {"rm", "--force", container_name}, std::filesystem::current_path());
}

bool isRepositoryDirectory(const std::filesystem::path& directory)
{
   return std::filesystem::is_regular_file(directory / "CMakeLists.txt") && std::filesystem::is_directory(directory / "data");
}
