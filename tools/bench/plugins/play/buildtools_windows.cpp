#include "buildtools.h"

#include <chrono>
#include <cstdlib>
#include <format>
#include <iterator>
#include <optional>
#include <string_view>
#include <thread>
#include <utility>

#include "childprocess.h"
#include "executablefile.h"

namespace
{
constexpr auto build_tools_directory_name = "build_tools";

constexpr std::string_view git_name = "git";
constexpr std::string_view uv_name = "uv";
constexpr std::string_view docker_name = "docker";

// visual studio's id of the newest x64 compiler its version has
constexpr auto compiler_component = "Microsoft.VisualStudio.Component.VC.Tools.x86.x64";

// the c++ build tools with only the parts the game needs; the workload's recommended parts, which
// would come with --includeRecommended, add test tools and a package manager
constexpr auto compiler_components =
   "--add Microsoft.VisualStudio.Workload.VCTools "
   "--add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 "
   "--add Microsoft.VisualStudio.Component.VC.CMake.Project "
   "--add Microsoft.VisualStudio.Component.Windows11SDK.26100";

// this id is always the newest visual studio; those with a year in them stay at that year's
constexpr auto compiler_package = "Microsoft.VisualStudio.BuildTools";

constexpr auto process_poll_interval = std::chrono::milliseconds(5);

std::optional<std::filesystem::path> environmentPath(const char* variable_name)
{
   const auto* value = std::getenv(variable_name);
   return (value != nullptr) ? std::optional<std::filesystem::path>{value} : std::nullopt;
}

/// \brief runs a short program to its end
/// \return its output lines, empty when it could not be started
std::vector<std::string> readProgramOutput(const ChildProcess::StartParameters& parameters)
{
   ChildProcess process;
   if (!process.start(parameters))
   {
      return {};
   }

   std::vector<std::string> output_lines;
   auto ending = process.takeEnding();
   while (!ending.has_value())
   {
      std::this_thread::sleep_for(process_poll_interval);
      ending = process.takeEnding();
   }
   return process.takeOutputLines();
}

/// \brief the newest visual studio or build tools with a c++ compiler, wherever they are installed
std::optional<std::filesystem::path> findVisualStudio()
{
   // every visual studio installer since 2017 puts vswhere here
   const auto program_files = environmentPath("ProgramFiles(x86)");
   if (!program_files.has_value())
   {
      return std::nullopt;
   }

   const auto installer_directory = *program_files / "Microsoft Visual Studio" / "Installer";
   const auto vswhere = installer_directory / "vswhere.exe";
   std::error_code error;
   if (!std::filesystem::is_regular_file(vswhere, error))
   {
      return std::nullopt;
   }

   const auto output_lines = readProgramOutput(
      {._executable = vswhere,
       ._arguments =
          {"-latest", "-prerelease", "-products", "*", "-requires", compiler_component, "-property", "installationPath", "-utf8", "-nologo"
          },
       ._working_directory = installer_directory}
   );

   if (output_lines.empty() || output_lines.front().empty())
   {
      return std::nullopt;
   }

   const auto& installation = output_lines.front();
   return std::filesystem::path(std::u8string(installation.begin(), installation.end()));
}

/// \brief where a tool can be when it is installed but not on the PATH, as in this tool's own
///        environment right after it installed one
std::vector<std::filesystem::path> toolDirectories(std::string_view name, const std::filesystem::path& repository_directory)
{
   const auto tools_directory = repository_directory / build_tools_directory_name;
   const auto program_files = environmentPath("ProgramFiles").value_or(std::filesystem::path{});
   const auto local_data = environmentPath("LOCALAPPDATA").value_or(std::filesystem::path{});

   // winget links the programs it unpacks from a zip here
   const auto winget_links = local_data / "Microsoft" / "WinGet" / "Links";

   if (name == git_name)
   {
      return {tools_directory / "git" / "cmd", program_files / "Git" / "cmd", winget_links};
   }
   if (name == uv_name)
   {
      return {tools_directory / "uv", winget_links};
   }
   if (name == docker_name)
   {
      return {program_files / "Docker" / "Docker" / "resources" / "bin"};
   }
   return {};
}

/// \return the directory of a tool that is not on the PATH, nothing when it is on the PATH or not installed
std::optional<std::filesystem::path> findOutsidePath(std::string_view name, const std::filesystem::path& repository_directory)
{
   if (findExecutable(name))
   {
      return std::nullopt;
   }

   for (const auto& directory : toolDirectories(name, repository_directory))
   {
      std::error_code error;
      if (std::filesystem::is_regular_file(directory / executableFileName(name), error))
      {
         return directory;
      }
   }
   return std::nullopt;
}

bool isInstalled(std::string_view name, const std::filesystem::path& repository_directory)
{
   return findExecutable(name).has_value() || findOutsidePath(name, repository_directory).has_value();
}

PlatformCommand
wingetInstallCommand(std::string_view package, std::vector<std::string> package_options, const std::filesystem::path& working_directory)
{
   std::vector<std::string> arguments{
      "install",
      "--id",
      std::string{package},
      "--exact",
      "--source",
      "winget",
      "--accept-source-agreements",
      "--accept-package-agreements",
      "--disable-interactivity",
   };
   arguments.insert(arguments.end(), std::make_move_iterator(package_options.begin()), std::make_move_iterator(package_options.end()));
   return {._start = {._executable = "winget", ._arguments = std::move(arguments), ._working_directory = working_directory}};
}

std::string utf8Path(std::filesystem::path path)
{
   const auto text = path.make_preferred().u8string();
   return {text.begin(), text.end()};
}
MissingBuildTool missingGit(const std::filesystem::path& repository_directory)
{
   const auto directory = utf8Path(repository_directory / build_tools_directory_name / "git");
   return {
      ._name = "Git",
      ._hint = std::format("Fetches the libraries the game is built with. Goes into {}.", directory),
      ._license_address = "https://github.com/git-for-windows/git/blob/HEAD/COPYING",
      ._install_command = wingetInstallCommand("Git.MinGit", {"--location", directory}, repository_directory),
   };
}

MissingBuildTool missingCompiler(const std::filesystem::path& repository_directory)
{
   // --passive shows the installer's own progress window, since it writes nothing to its output
   const auto directory = utf8Path(repository_directory / build_tools_directory_name / "msvc");
   const auto installer_options = std::format("--passive --wait --norestart --installPath \"{}\" {}", directory, compiler_components);
   return {
      ._name = "Microsoft's C++ Build Tools",
      ._hint = std::format(
         "The compiler and CMake, several gigabytes. They go into {}; the Windows SDK and the installer itself always go into "
         "Program Files. Windows asks for administrator rights.",
         directory
      ),
      ._license_address = "https://visualstudio.microsoft.com/license-terms/",
      ._install_command = wingetInstallCommand(compiler_package, {"--override", installer_options}, repository_directory),
   };
}

MissingBuildTool missingDocker(const std::filesystem::path& repository_directory)
{
   return {
      ._name = "Docker Desktop",
      ._hint =
         "Runs the compilers for Linux, WebAssembly and Switch, several gigabytes with the first build. It always goes into Program "
         "Files. Windows asks for administrator rights.",
      ._license_address = "https://www.docker.com/legal/docker-subscription-service-agreement",
      ._next_step = "Start Docker Desktop once and finish its setup, which can ask to restart Windows",
      ._install_command = wingetInstallCommand("Docker.DockerDesktop", {}, repository_directory),
   };
}

MissingBuildTool missingUv(const std::filesystem::path& repository_directory)
{
   const auto directory = utf8Path(repository_directory / build_tools_directory_name / "uv");
   return {
      ._name = "uv",
      ._hint = std::format("Runs the small web server that shows the game in the browser. Goes into {}.", directory),
      ._license_address = "https://github.com/astral-sh/uv/blob/HEAD/README.md#license",
      ._install_command = wingetInstallCommand("astral-sh.uv", {"--location", directory}, repository_directory),
   };
}

std::vector<MissingBuildTool> findMissingNativeTools(const std::filesystem::path& repository_directory)
{
   std::vector<MissingBuildTool> missing_tools;

   // git comes first: it is small, and an installer that asks for a restart ends the sequence
   if (!isInstalled(git_name, repository_directory))
   {
      missing_tools.push_back(missingGit(repository_directory));
   }

   if (!findVisualStudio() || !findExecutable(findCmake()))
   {
      missing_tools.push_back(missingCompiler(repository_directory));
   }
   return missing_tools;
}
}  // namespace

std::vector<MissingBuildTool>
findMissingBuildTools(Platform platform, ToolPurpose purpose, const std::filesystem::path& repository_directory)
{
   const auto is_build = (purpose == ToolPurpose::Build);
   if (platform == nativePlatform())
   {
      return is_build ? findMissingNativeTools(repository_directory) : std::vector<MissingBuildTool>{};
   }

   // the other platforms build in a container, and the linux game also runs in one
   const auto needs_docker = is_build || (platform == Platform::Linux);
   if (needs_docker && !isInstalled(docker_name, repository_directory))
   {
      return {missingDocker(repository_directory)};
   }

   const auto needs_uv = !is_build && (platform == Platform::WebAssembly);
   if (needs_uv && !isInstalled(uv_name, repository_directory))
   {
      return {missingUv(repository_directory)};
   }

   return {};
}

std::filesystem::path findBuildTool(std::string_view name, const std::filesystem::path& repository_directory)
{
   const auto directory = findOutsidePath(name, repository_directory);
   return directory.has_value() ? *directory / executableFileName(name) : std::filesystem::path{name};
}

std::map<std::string, std::string> buildToolsEnvironment(const std::filesystem::path& repository_directory)
{
   std::string added_directories;
   for (const auto name : {git_name, uv_name, docker_name})
   {
      if (const auto directory = findOutsidePath(name, repository_directory); directory.has_value())
      {
         added_directories += utf8Path(*directory) + ";";
      }
   }

   if (added_directories.empty())
   {
      return {};
   }

   const auto search_path = environmentPath("PATH").value_or(std::filesystem::path{}).u8string();
   return {{"PATH", added_directories + std::string(search_path.begin(), search_path.end())}};
}

/// \brief the cmake of the newest visual studio with a compiler, or the one on the PATH when it has none
///
/// a cmake on the PATH can be older than the installed visual studio and then finds no generator for it
std::filesystem::path findCmake()
{
   const auto visual_studio = findVisualStudio();
   if (!visual_studio.has_value())
   {
      return "cmake";
   }

   const auto cmake = *visual_studio / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe";
   std::error_code error;
   return std::filesystem::is_regular_file(cmake, error) ? cmake : std::filesystem::path{"cmake"};
}
