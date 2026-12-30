#include "platformcommands.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <utility>

#include "buildtools.h"
#include "icons.h"
#include "launchsetup.h"
#include "nativebuild.h"
#include "toolname.h"

namespace
{
constexpr auto native_build_configuration = "Release";

// the shipping build's cmake options differ from the development build's
constexpr auto shipping_option = "-DDECEPTUS_DEVELOPMENT_MODE=OFF";
constexpr auto data_archive = "data.pak";
constexpr auto release_directory_name = "release";

// the image the linux build makes from docker/Dockerfile.dev, with the game's linux libraries
constexpr auto linux_image = "deceptus-engine-dev";
constexpr auto linux_build_directory = "build_linux";

constexpr auto web_assembly_image = "emscripten/emsdk";
constexpr auto web_assembly_build_directory = "build_wasm";
constexpr auto web_assembly_page = "deceptus.html";

// the port lab/wasm_browser_test/serve.py listens on
constexpr auto web_assembly_address = "http://localhost:9080/deceptus.html";

// pinned like .github/workflows/switch.yml and doc/switch_build.md, which name the same tag
constexpr auto switch_image = "devkitpro/devkita64:20260219";
constexpr auto switch_build_directory = "build_switch_engine";
constexpr auto switch_program = "deceptus.nro";

constexpr auto container_workspace = "/workspace";
constexpr auto container_launch_configuration = "/tmp/launch_configuration.json";

PlatformCommand
localCommand(std::filesystem::path executable, std::vector<std::string> arguments, const std::filesystem::path& working_directory)
{
   return {._start = {._executable = std::move(executable), ._arguments = std::move(arguments), ._working_directory = working_directory}};
}

/// \brief a command of docker or uv, which can be installed without being on the PATH
PlatformCommand
toolCommand(std::string_view tool_name, std::vector<std::string> arguments, const std::filesystem::path& repository_directory)
{
   auto command = localCommand(findBuildTool(tool_name, repository_directory), std::move(arguments), repository_directory);
   command._start._additional_environment = buildToolsEnvironment(repository_directory);
   return command;
}

/// \brief fails when docker is installed but not running, before a container command fails with docker's own message
PlatformCommand checkDockerCommand(const std::filesystem::path& repository_directory)
{
   auto command = toolCommand("docker", {"version", "--format", "Docker {{.Server.Version}}"}, repository_directory);
   command._failure_reason = "Docker is not running. Start Docker Desktop, then try again.";
   return command;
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

   auto command = toolCommand("docker", std::move(arguments), repository_directory);
   command._container_name = container_name;
   return command;
}

std::vector<PlatformCommand> nativeBuildCommands(
   const std::filesystem::path& repository_directory,
   const std::filesystem::path& build_directory,
   const std::vector<std::string>& configure_options
)
{
   const auto cmake = findCmake();
   const auto layout = nativeBuildLayout();
   std::vector<std::string> configure_arguments{"-S", repository_directory.string(), "-B", build_directory.string()};
   configure_arguments.insert(configure_arguments.end(), layout._configure_options.begin(), layout._configure_options.end());
   configure_arguments.insert(configure_arguments.end(), configure_options.begin(), configure_options.end());

   const auto environment = buildToolsEnvironment(repository_directory);
   auto configure = localCommand(cmake, std::move(configure_arguments), repository_directory);
   configure._start._additional_environment = environment;
   auto build = localCommand(
      cmake,
      {"--build",
       build_directory.string(),
       "--config",
       native_build_configuration,
       "--target",
       std::string{game_target_name},
       "--parallel"},
      repository_directory
   );

   // msbuild keeps worker nodes alive after a build, and they would hold the output pipe open
   // so the build would never be seen to end; other build tools ignore the variable
   build._start._additional_environment = environment;
   build._start._additional_environment.insert_or_assign("MSBUILDDISABLENODEREUSE", "1");
   return {std::move(configure), std::move(build)};
}

std::string lowercasePlatformName(Platform platform)
{
   std::string name{platformName(platform)};
   std::ranges::transform(name, name.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
   std::ranges::replace(name, ' ', '-');
   return name;
}

std::string containerName(Platform platform, std::string_view purpose)
{
   return std::format("{}-{}-{}", tool_name, lowercasePlatformName(platform), purpose);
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

std::expected<PlatformCommand, std::string> nativeStartCommand(const StartContext& context)
{
   if (const auto found = requireFile(context._native_executable, "Build it first or pick another executable."); !found)
   {
      return std::unexpected(found.error());
   }

   // a development build reads the loose data directory relative to its working directory, so a game
   // without data next to it runs in the repository
   const auto executable_directory = context._native_executable.parent_path();
   const auto working_directory =
      std::filesystem::is_directory(executable_directory / "data") ? executable_directory : context._repository_directory;

   auto command = localCommand(context._native_executable, {}, working_directory);
   command._start._additional_environment = {{launch_configuration_variable, context._launch_configuration_file.string()}};
   return command;
}

std::vector<PlatformCommand> linuxContainerBuildCommands(const std::filesystem::path& repository_directory)
{
   // cached by docker after the first run, so it costs nothing while the dockerfile is unchanged
   auto image = toolCommand("docker", {"build", "--tag", linux_image, "--file", "docker/Dockerfile.dev", "docker"}, repository_directory);
   auto build =
      containerCommand(repository_directory, containerName(Platform::Linux, "build"), {}, linux_image, {"bash", "docker/build.sh"});
   return {checkDockerCommand(repository_directory), std::move(image), std::move(build)};
}

std::expected<PlatformCommand, std::string> linuxContainerStartCommand(const StartContext& context)
{
   const auto game = context._repository_directory / linux_build_directory / game_target_name;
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
      {std::format("./{}/{}", linux_build_directory, game_target_name)}
   );
}

std::vector<PlatformCommand> webAssemblyBuildCommands(const std::filesystem::path& repository_directory)
{
   const auto script =
      std::format("emcmake cmake -S . -B {0} -DCMAKE_BUILD_TYPE=Release && cmake --build {0} -j$(nproc)", web_assembly_build_directory);
   return {
      checkDockerCommand(repository_directory),
      containerCommand(repository_directory, containerName(Platform::WebAssembly, "build"), {}, web_assembly_image, {"bash", "-c", script})
   };
}

std::expected<PlatformCommand, std::string> webAssemblyStartCommand(const StartContext& context)
{
   const auto page = context._repository_directory / web_assembly_build_directory / web_assembly_page;
   if (const auto found = requireFile(page, "Build WebAssembly first."); !found)
   {
      return std::unexpected(found.error());
   }

   const auto server_project = context._repository_directory / "lab" / "wasm_browser_test";
   auto command = toolCommand(
      "uv", {"run", "--project", server_project.string(), "python", (server_project / "serve.py").string()}, context._repository_directory
   );

   // python buffers its output when it goes into a pipe, which would hold the server's lines back
   command._start._additional_environment.insert_or_assign("PYTHONUNBUFFERED", "1");
   return command;
}

std::vector<PlatformCommand> switchBuildCommands(const std::filesystem::path& repository_directory)
{
   return {
      checkDockerCommand(repository_directory),
      containerCommand(
         repository_directory,
         containerName(Platform::Switch, "build"),
         {},
         switch_image,
         {"bash", "docker/build_switch.sh", ".", switch_build_directory}
      )
   };
}

std::expected<PlatformCommand, std::string> switchStartCommand(const StartContext& context)
{
   if (const auto found = requireFile(context._emulator_executable, "Pick the Ryujinx executable under Switch emulator."); !found)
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
      case Platform::MacOS:
         return "macOS";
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
      case Platform::MacOS:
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
   if (platform == nativePlatform())
   {
      return nativeBuildCommands(repository_directory, repository_directory / nativeBuildLayout()._development_build_directory, {});
   }

   switch (platform)
   {
      case Platform::Linux:
         return linuxContainerBuildCommands(repository_directory);
      case Platform::WebAssembly:
         return webAssemblyBuildCommands(repository_directory);
      case Platform::Switch:
         return switchBuildCommands(repository_directory);
      case Platform::Windows:
      case Platform::MacOS:
         // built only on their own system, which availablePlatforms() reflects
         return {};
   }

   return {};
}

std::expected<std::vector<PlatformCommand>, std::string> startCommands(Platform platform, const StartContext& context)
{
   const auto single_command = [](PlatformCommand command) { return std::vector<PlatformCommand>{std::move(command)}; };

   if (platform == nativePlatform())
   {
      return nativeStartCommand(context).transform(single_command);
   }

   switch (platform)
   {
      case Platform::Linux:
         return linuxContainerStartCommand(context).transform(
            [&context](PlatformCommand command)
            { return std::vector<PlatformCommand>{checkDockerCommand(context._repository_directory), std::move(command)}; }
         );
      case Platform::WebAssembly:
         return webAssemblyStartCommand(context).transform(single_command);
      case Platform::Switch:
         return switchStartCommand(context).transform(single_command);
      case Platform::Windows:
      case Platform::MacOS:
         break;
   }

   return std::unexpected(std::format("{} is started only on {} itself.", platformName(platform), platformName(platform)));
}

std::filesystem::path nativeBuildExecutable(const std::filesystem::path& repository_directory)
{
   const auto layout = nativeBuildLayout();
   return repository_directory / layout._development_build_directory / layout._game_in_build_directory;
}

std::vector<PlatformCommand> releaseBuildCommands(const std::filesystem::path& repository_directory)
{
   return nativeBuildCommands(repository_directory, repository_directory / nativeBuildLayout()._release_build_directory, {shipping_option});
}

std::vector<std::filesystem::path> releaseFiles(const std::filesystem::path& repository_directory)
{
   const auto layout = nativeBuildLayout();
   const auto build_directory = repository_directory / layout._release_build_directory;
   return {
      build_directory / layout._game_in_build_directory,
      build_directory / data_archive,
   };
}

std::filesystem::path releaseDirectory(const std::filesystem::path& repository_directory)
{
   return repository_directory / release_directory_name / lowercasePlatformName(nativePlatform());
}

std::string_view webAssemblyAddress()
{
   return web_assembly_address;
}

PlatformCommand removeContainerCommand(const std::string& container_name)
{
   return toolCommand("docker", {"rm", "--force", container_name}, std::filesystem::current_path());
}

bool isRepositoryDirectory(const std::filesystem::path& directory)
{
   return std::filesystem::is_regular_file(directory / "CMakeLists.txt") && std::filesystem::is_directory(directory / "data");
}
