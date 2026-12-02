#include "recordingplugin.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <ranges>

#include "imgui.h"

#include "commandline.h"
#include "directorysearch.h"
#include "icons.h"
#include "numberparsing.h"
#include "pathinput.h"
#include "platformcommands.h"
#include "playsettings.h"
#include "settingsdirectory.h"
#include "sidebarlayout.h"
#include "textinput.h"
#include "theme.h"

namespace
{
// the size of the masters the readme media were made from: twice the engine's 640x360 view
constexpr auto default_window_width = 1280;
constexpr auto default_window_height = 720;

// the game refuses windows smaller than its view
constexpr auto minimum_window_width = 640;
constexpr auto minimum_window_height = 360;

constexpr auto default_duration_seconds = 8.0;
constexpr auto default_settle_seconds = 2.0;
constexpr auto default_still_seconds = "1, 2, 3, 4";
constexpr auto default_frame_rate = 20u;
constexpr auto minimum_video_quality = 1;
constexpr auto maximum_video_quality = 100;

constexpr auto maximum_log_lines = 20000u;
constexpr auto main_menu_label = "Main menu";
constexpr auto seconds_step = 0.5;
constexpr auto megabytes_step = 0.5;
constexpr auto fast_step = 1.0;  // with ctrl held

enum ExitCode
{
   exit_code_derivation_failed = 2,
};

/// \brief prints what deriving the media reports, for the command line
class ConsoleReport : public ProgressReport
{
public:
   void addLine(const std::string& line) override
   {
      std::cout << line << std::endl;
   }

   void setFraction(float /*fraction*/) override
   {
   }

   [[nodiscard]] bool isStopRequested() const override
   {
      return false;
   }
};

std::filesystem::path findRepositoryDirectory(const std::filesystem::path& data_directory)
{
   const auto stored_directory = loadPlaySettings()._repository_directory;
   if (isRepositoryDirectory(stored_directory))
   {
      return stored_directory;
   }

   const auto data_parent = data_directory.parent_path();
   return isRepositoryDirectory(data_parent) ? data_parent : std::filesystem::path{};
}

/// \brief where masters and assets go: below the repository, in a directory git ignores
std::filesystem::path defaultOutputDirectory(const std::filesystem::path& repository_directory)
{
   return repository_directory.empty() ? (settingsDirectory() / "recording") : (repository_directory / "output" / "recording");
}

std::filesystem::path installDirectory(const std::filesystem::path& repository_directory)
{
   return repository_directory / "doc" / "screenshots";
}

/// \brief reads "1, 2.5, 4" into seconds; empty entries are skipped
std::optional<std::vector<double>> parseSecondsList(std::string_view text)
{
   std::vector<double> seconds;
   for (const auto entry : std::views::split(text, ','))
   {
      auto entry_text = std::string_view{entry.begin(), entry.end()};
      const auto first = entry_text.find_first_not_of(' ');
      const auto last = entry_text.find_last_not_of(' ');
      if (first == std::string_view::npos)
      {
         continue;
      }

      const auto value = parseNumber<double>(entry_text.substr(first, last - first + 1));
      if (!value.has_value() || (*value < 0.0))
      {
         return std::nullopt;
      }
      seconds.push_back(*value);
   }
   return seconds;
}

std::string levelLabel(const std::string& level_name)
{
   // "data/level-catacombs/level.json" reads best as its directory, "level-catacombs"
   const auto directory_name = std::filesystem::path(level_name).parent_path().filename().string();
   return directory_name.empty() ? level_name : directory_name;
}

void drawHint(const char* text)
{
   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped("%s", text);
   ImGui::PopStyleColor();
}

ImVec4 textColour(GameLogLine::Level level)
{
   switch (level)
   {
      case GameLogLine::Level::Warning:
         return warningTextColour();
      case GameLogLine::Level::Error:
         return errorTextColour();
      case GameLogLine::Level::Information:
         break;
   }

   return ImGui::GetStyleColorVec4(ImGuiCol_Text);
}

std::string_view phaseText(GameRecorder::Phase phase)
{
   switch (phase)
   {
      case GameRecorder::Phase::Idle:
         break;
      case GameRecorder::Phase::WaitingForLevel:
         return "Starting the game and loading the level...";
      case GameRecorder::Phase::Settling:
         return "The level has loaded; recording starts in a moment...";
      case GameRecorder::Phase::Capturing:
         return "Recording; play the game now.";
   }

   return {};
}

/// \brief the command line option `name` as a number, or the fallback when it is not given
template <typename Number>
std::optional<Number> numberOption(const CommandLine& command_line, std::string_view name, Number fallback)
{
   const auto text = command_line.optionValue(name, "");
   if (!text.has_value() && !command_line.hasOption(name, ""))
   {
      return fallback;
   }

   if (!text.has_value())
   {
      std::cerr << "[!] " << name << " needs a value" << std::endl;
      return std::nullopt;
   }

   const auto value = parseNumber<Number>(*text);
   if (!value.has_value())
   {
      std::cerr << "[!] bad value for " << name << std::endl;
   }
   return value;
}

template <typename Number>
std::optional<std::optional<Number>> optionalNumberOption(const CommandLine& command_line, std::string_view name)
{
   if (!command_line.hasOption(name, ""))
   {
      return std::optional<Number>{};
   }

   const auto value = numberOption<Number>(command_line, name, Number{});
   if (!value.has_value())
   {
      return std::nullopt;
   }
   return std::optional<Number>{*value};
}

bool readAssetSelection(std::string_view assets_text, MediaSettings& settings)
{
   settings._make_stills = false;
   settings._make_thumbnail = false;
   settings._make_mp4 = false;
   settings._make_gif = false;
   settings._make_itch_gif = false;

   for (const auto entry : std::views::split(assets_text, ','))
   {
      const auto asset = std::string_view{entry.begin(), entry.end()};
      if (asset == "stills")
      {
         settings._make_stills = true;
      }
      else if (asset == "thumbnail")
      {
         settings._make_thumbnail = true;
      }
      else if (asset == "mp4")
      {
         settings._make_mp4 = true;
      }
      else if (asset == "gif")
      {
         settings._make_gif = true;
      }
      else if (asset == "itch-gif")
      {
         settings._make_itch_gif = true;
      }
      else
      {
         std::cerr << "[!] unknown asset: " << asset << std::endl;
         return false;
      }
   }
   return true;
}

/// \brief the media settings the command line asks for, defaulting like the page does
std::optional<MediaSettings> readMediaSettings(const CommandLine& command_line, const std::filesystem::path& repository_directory)
{
   MediaSettings settings;
   const auto output_directory = defaultOutputDirectory(repository_directory);
   settings._master_path = command_line.optionValue("input", "i").value_or((output_directory / master_file_name).string());
   settings._output_directory = command_line.optionValue("output-directory", "o").value_or(output_directory.string());

   if (
      const auto assets_text = command_line.optionValue("assets", "");
      assets_text.has_value() && !readAssetSelection(*assets_text, settings)
   )
   {
      return std::nullopt;
   }

   if (const auto stills_text = command_line.optionValue("stills", ""); stills_text.has_value())
   {
      const auto still_seconds = parseSecondsList(*stills_text);
      if (!still_seconds.has_value())
      {
         std::cerr << "[!] bad value for stills" << std::endl;
         return std::nullopt;
      }
      settings._still_seconds = *still_seconds;
   }

   const auto hero_still_seconds = optionalNumberOption<double>(command_line, "hero-still");
   const auto frames_per_second = numberOption<std::uint32_t>(command_line, "fps", default_frame_rate);
   const auto start_seconds = optionalNumberOption<double>(command_line, "start");
   const auto duration_seconds = optionalNumberOption<double>(command_line, "duration");
   const auto gif_width = optionalNumberOption<std::uint32_t>(command_line, "gif-width");
   const auto gif_megabytes = numberOption<double>(command_line, "gif-megabytes", settings._gif_megabytes);
   const auto itch_megabytes = numberOption<double>(command_line, "itch-megabytes", settings._itch_megabytes);
   const auto video_quality = numberOption<std::uint32_t>(command_line, "video-quality", settings._video_quality);

   const auto is_any_invalid = !hero_still_seconds || !frames_per_second || !start_seconds || !duration_seconds || !gif_width ||
                               !gif_megabytes || !itch_megabytes || !video_quality;
   if (is_any_invalid)
   {
      return std::nullopt;
   }

   settings._hero_still_seconds = *hero_still_seconds;
   settings._frames_per_second = *frames_per_second;
   settings._start_seconds = *start_seconds;
   settings._duration_seconds = *duration_seconds;
   settings._gif_width = *gif_width;
   settings._gif_megabytes = *gif_megabytes;
   settings._itch_megabytes = *itch_megabytes;
   settings._video_quality = std::clamp<std::uint32_t>(*video_quality, minimum_video_quality, maximum_video_quality);

   if (command_line.hasOption("install", ""))
   {
      if (repository_directory.empty())
      {
         std::cerr << "[!] --install needs the engine repository; run the workbench inside it" << std::endl;
         return std::nullopt;
      }
      settings._install_directory = installDirectory(repository_directory);
   }

   return settings;
}

bool inputSeconds(const char* label, double& seconds)
{
   if (!ImGui::InputDouble(label, &seconds, seconds_step, fast_step, "%.2f s"))
   {
      return false;
   }

   seconds = std::max(seconds, 0.0);
   return true;
}
}  // namespace

RecordingPlugin::RecordingPlugin()
    : _data_directory(findDataDirectory().value_or(std::filesystem::absolute("data"))),
      _repository_directory(findRepositoryDirectory(_data_directory)),
      _window_width(default_window_width),
      _window_height(default_window_height),
      _duration_seconds(default_duration_seconds),
      _settle_seconds(default_settle_seconds),
      _output_directory(defaultOutputDirectory(_repository_directory).string()),
      _still_seconds_text(default_still_seconds)
{
   _level_names = readLevelNames(_data_directory);
   _master_path = (std::filesystem::path(_output_directory) / master_file_name).string();
   _frame_rate_index = static_cast<int>(std::ranges::find(valid_gif_frame_rates, default_frame_rate) - valid_gif_frame_rates.begin());

   if (const auto game_executable = findGameExecutable(_data_directory); game_executable.has_value())
   {
      _game_executable = game_executable->string();
   }
   else if (!_repository_directory.empty() && std::filesystem::is_regular_file(windowsBuildExecutable(_repository_directory)))
   {
      _game_executable = windowsBuildExecutable(_repository_directory).string();
   }
}

std::string_view RecordingPlugin::commandName() const
{
   return "make_media";
}

std::string_view RecordingPlugin::title() const
{
   return "Recording";
}

std::string_view RecordingPlugin::category() const
{
   return "game setup";
}

std::string_view RecordingPlugin::description() const
{
   return "Records the game into a lossless master and cuts the README and itch.io media from it.";
}

char16_t RecordingPlugin::icon() const
{
   return Icon::record;
}

void RecordingPlugin::drawUi()
{
   collectProgress();
   drawSidebarLayout(default_sidebar_width, 0.0f, [this]() { drawSettings(); }, [this]() { drawLog(); });
}

void RecordingPlugin::drawSettings()
{
   drawGameSection();
   drawRecordingSection();
   drawMediaSection();
   drawAssetSection();
}

void RecordingPlugin::drawGameSection()
{
   ImGui::SeparatorText("Game");
   inputPath("Executable", _game_executable, {._extension = ".exe"});

   const auto has_level = (_selected_level_index >= 0) && (_selected_level_index < static_cast<int>(_level_names.size()));
   const auto selected_label = has_level ? levelLabel(_level_names[_selected_level_index]) : std::string{main_menu_label};
   if (ImGui::BeginCombo("Level", selected_label.c_str()))
   {
      if (ImGui::Selectable(main_menu_label, !has_level))
      {
         _selected_level_index = -1;
      }

      for (auto level_index = 0; level_index < static_cast<int>(_level_names.size()); level_index++)
      {
         ImGui::PushID(level_index);
         if (ImGui::Selectable(levelLabel(_level_names[level_index]).c_str(), level_index == _selected_level_index))
         {
            _selected_level_index = level_index;
         }
         ImGui::PopID();
      }
      ImGui::EndCombo();
   }

   ImGui::BeginDisabled(!has_level);
   ImGui::Checkbox("Start at checkpoint", &_is_checkpoint_set);
   ImGui::BeginDisabled(!_is_checkpoint_set);
   if (ImGui::InputInt("Checkpoint", &_checkpoint_index))
   {
      _checkpoint_index = std::max(_checkpoint_index, 0);
   }
   ImGui::EndDisabled();
   ImGui::EndDisabled();

   if (ImGui::InputInt("Width", &_window_width))
   {
      _window_width = std::max(_window_width, minimum_window_width);
   }
   if (ImGui::InputInt("Height", &_window_height))
   {
      _window_height = std::max(_window_height, minimum_window_height);
   }

   if (!has_level)
   {
      drawHint("Without a level the recording starts once a level is loaded from the menu.");
   }
}

void RecordingPlugin::drawRecordingSection()
{
   ImGui::SeparatorText("Recording");
   inputSeconds("Duration", _duration_seconds);
   inputSeconds("Settle time", _settle_seconds);
   ImGui::Checkbox("Close the game afterwards", &_is_game_closed_afterwards);
   inputPath("Output", _output_directory, {._purpose = FilePicker::Purpose::Folder});

   ImGui::BeginDisabled(isBusy() || _game_executable.empty());
   if (iconButton(Icon::record, "Record", ButtonRole::Primary))
   {
      startRecording();
   }
   ImGui::EndDisabled();

   ImGui::SameLine();
   ImGui::BeginDisabled(!isBusy());
   if (iconButton(Icon::stop, "Stop"))
   {
      _recorder.stop();
      _derivation.requestStop();
   }
   ImGui::EndDisabled();

   drawStatusMessage(_status);
}

void RecordingPlugin::drawMediaSection()
{
   ImGui::SeparatorText("Media");
   inputPath("Master", _master_path, {._extension = ".frames"});

   inputText("Stills", _still_seconds_text);
   ImGui::Checkbox("Hero still", &_is_hero_still_set);
   ImGui::BeginDisabled(!_is_hero_still_set);
   inputSeconds("Hero still at", _hero_still_seconds);
   ImGui::EndDisabled();

   const auto frame_rate_label = std::format("{} fps", valid_gif_frame_rates[_frame_rate_index]);
   if (ImGui::BeginCombo("Frame rate", frame_rate_label.c_str()))
   {
      for (auto rate_index = 0; rate_index < static_cast<int>(valid_gif_frame_rates.size()); rate_index++)
      {
         if (ImGui::Selectable(std::format("{} fps", valid_gif_frame_rates[rate_index]).c_str(), rate_index == _frame_rate_index))
         {
            _frame_rate_index = rate_index;
         }
      }
      ImGui::EndCombo();
   }

   ImGui::Checkbox("Start", &_is_start_set);
   ImGui::BeginDisabled(!_is_start_set);
   inputSeconds("Start at", _start_seconds);
   ImGui::EndDisabled();

   ImGui::Checkbox("Length", &_is_duration_set);
   ImGui::BeginDisabled(!_is_duration_set);
   inputSeconds("Length of the clip", _animation_duration_seconds);
   ImGui::EndDisabled();
}

void RecordingPlugin::drawAssetSection()
{
   ImGui::Checkbox("Stills and screenshot.png", &_media_settings._make_stills);
   ImGui::Checkbox("thumbnail.png", &_media_settings._make_thumbnail);
   ImGui::Checkbox("gameplay.mp4", &_media_settings._make_mp4);
   ImGui::Checkbox("gameplay.gif", &_media_settings._make_gif);
   ImGui::Checkbox("gameplay_itch.gif", &_media_settings._make_itch_gif);

   ImGui::InputDouble("GIF budget", &_media_settings._gif_megabytes, megabytes_step, fast_step, "%.1f MB");
   ImGui::InputDouble("itch.io budget", &_media_settings._itch_megabytes, megabytes_step, fast_step, "%.1f MB");

   ImGui::Checkbox("GIF width", &_is_gif_width_set);
   ImGui::BeginDisabled(!_is_gif_width_set);
   if (ImGui::InputInt("Start width", &_gif_width))
   {
      _gif_width = std::max(_gif_width, minimum_window_width);
   }
   ImGui::EndDisabled();

   auto video_quality = static_cast<int>(_media_settings._video_quality);
   if (ImGui::SliderInt("Video quality", &video_quality, minimum_video_quality, maximum_video_quality))
   {
      _media_settings._video_quality = static_cast<std::uint32_t>(video_quality);
   }

   ImGui::BeginDisabled(_repository_directory.empty());
   ImGui::Checkbox("Install into doc/screenshots", &_is_installed);
   ImGui::EndDisabled();

   ImGui::BeginDisabled(isBusy());
   if (iconButton(Icon::image, "Make Media", ButtonRole::Primary))
   {
      startMediaDerivation();
   }
   ImGui::EndDisabled();
}

void RecordingPlugin::drawLog()
{
   if (isBusy())
   {
      const auto fraction = _derivation.isRunning() ? _derivation.fraction() : _recorder.captureFraction();
      ImGui::ProgressBar(fraction, {-1.0f, 0.0f});
   }

   ImGui::BeginChild("recording log", {0.0f, 0.0f}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
   if (_log_lines.empty())
   {
      drawEmptyState(Icon::record, "Nothing Recorded Yet", "Record the game, or make the media from a master recorded before.");
   }

   ImGui::PushFont(workbenchFonts()._code);
   for (const auto& line : _log_lines)
   {
      ImGui::PushStyleColor(ImGuiCol_Text, textColour(line._level));
      ImGui::TextUnformatted(line._text.c_str());
      ImGui::PopStyleColor();
   }
   ImGui::PopFont();

   if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
   {
      ImGui::SetScrollHereY(1.0f);
   }
   ImGui::EndChild();
}

void RecordingPlugin::startRecording()
{
   const std::filesystem::path master_path = std::filesystem::path(_output_directory) / master_file_name;

   RecordingSettings settings{
      ._game_executable = _game_executable,
      ._repository_directory = _repository_directory,
      ._duration_seconds = _duration_seconds,
      ._settle_seconds = _settle_seconds,
      ._is_game_closed_afterwards = _is_game_closed_afterwards,
      ._master_path = master_path,
   };

   // the recording shows the game rather than its splash screen, in a window of a known size
   auto& launch_setup = settings._launch_setup;
   if ((_selected_level_index >= 0) && (_selected_level_index < static_cast<int>(_level_names.size())))
   {
      launch_setup._level_name = _level_names[_selected_level_index];
      if (_is_checkpoint_set)
      {
         launch_setup._checkpoint_index = _checkpoint_index;
      }
   }
   launch_setup._fullscreen = false;
   launch_setup._windowed_width = _window_width;
   launch_setup._windowed_height = _window_height;
   launch_setup._splash_screen = false;

   _log_lines.clear();
   if (const auto started = _recorder.start(settings); !started)
   {
      _status = StatusMessage::error(started.error());
      return;
   }

   _master_path = master_path.string();
   _status = StatusMessage::information(std::string{phaseText(_recorder.phase())});
}

void RecordingPlugin::startMediaDerivation()
{
   const auto still_seconds = parseSecondsList(_still_seconds_text);
   if (!still_seconds.has_value())
   {
      _status = StatusMessage::error("Stills takes seconds separated by commas, such as 1, 2.5, 4.");
      return;
   }

   auto settings = _media_settings;
   settings._master_path = _master_path;
   settings._output_directory = _output_directory;
   settings._still_seconds = *still_seconds;
   settings._hero_still_seconds = _is_hero_still_set ? std::optional{_hero_still_seconds} : std::nullopt;
   settings._frames_per_second = valid_gif_frame_rates[_frame_rate_index];
   settings._start_seconds = _is_start_set ? std::optional{_start_seconds} : std::nullopt;
   settings._duration_seconds = _is_duration_set ? std::optional{_animation_duration_seconds} : std::nullopt;
   settings._gif_width = _is_gif_width_set ? std::optional{static_cast<std::uint32_t>(_gif_width)} : std::nullopt;
   settings._install_directory = _is_installed ? std::optional{installDirectory(_repository_directory)} : std::nullopt;

   _log_lines.clear();
   _derivation.start([settings](ProgressReport& report) { return deriveMedia(settings, report); });
   _status = StatusMessage::information("Making the media...");
}

void RecordingPlugin::collectProgress()
{
   _recorder.update();
   for (const auto& line : _recorder.takeLines())
   {
      addLogLine(line);
   }

   if (_recorder.phase() != GameRecorder::Phase::Idle)
   {
      _status = StatusMessage::information(std::string{phaseText(_recorder.phase())});
   }

   if (const auto result = _recorder.takeResult(); result.has_value())
   {
      _status = result->has_value() ? StatusMessage::success(result->value()) : StatusMessage::error(result->error());
   }

   for (const auto& line : _derivation.takeLines())
   {
      addLogLine(line);
   }

   if (const auto result = _derivation.takeResult(); result.has_value())
   {
      _status = result->has_value() ? StatusMessage::success(result->value()) : StatusMessage::error(result->error());
   }
}

void RecordingPlugin::addLogLine(std::string_view line)
{
   _log_lines.push_back(parseGameLogLine(line));
   while (_log_lines.size() > maximum_log_lines)
   {
      _log_lines.pop_front();
   }
}

bool RecordingPlugin::isBusy() const
{
   return (_recorder.phase() != GameRecorder::Phase::Idle) || _derivation.isRunning();
}

int RecordingPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto data_directory = findDataDirectory().value_or(std::filesystem::absolute("data"));
   const auto settings = readMediaSettings(command_line, findRepositoryDirectory(data_directory));
   if (!settings.has_value())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   ConsoleReport report;
   const auto result = deriveMedia(*settings, report);
   if (!result.has_value())
   {
      std::cerr << "[!] " << result.error() << std::endl;
      return exit_code_derivation_failed;
   }

   std::cout << result.value() << std::endl;
   return exit_code_success;
}

void RecordingPlugin::printUsage() const
{
   std::cout << "usage: workbench make_media [options]\n"
                "\n"
                "derives the publishable media from a master the Recording page recorded; recording\n"
                "itself needs the page, since the game is played while it records\n"
                "\n"
                "options:\n"
                "  -i, --input <file>            the master (default output/recording/master.frames in the repository)\n"
                "  -o, --output-directory <dir>  where the assets go (default: the master's default directory)\n"
                "  --assets <list>               subset of stills,thumbnail,mp4,gif,itch-gif (default: all)\n"
                "  --stills <seconds>            timestamps of the full resolution stills (default 1,2,3,4)\n"
                "  --hero-still <seconds>        the still that becomes screenshot.png (default: the first still)\n"
                "  --fps <rate>                  animation frame rate, 50, 25, 20, 10 or 5 (default 20)\n"
                "  --start <seconds>             where the animations start\n"
                "  --duration <seconds>          how long the animations are\n"
                "  --gif-width <pixels>          width the gif ladder starts at (default: the master's)\n"
                "  --gif-megabytes <size>        budget of gameplay.gif (default 8)\n"
                "  --itch-megabytes <size>       budget of gameplay_itch.gif (default 3, itch.io's limit)\n"
                "  --video-quality <1..100>      quality of gameplay.mp4 (default 90)\n"
                "  --install                     copy screenshot.png, gameplay.gif and gameplay.mp4 into doc/screenshots\n";
}
