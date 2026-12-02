#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

#include "backgroundtask.h"

/// \brief which publishable assets to derive from a master, and how
///
/// the defaults are those of the ffmpeg tool this replaces, lab/media_assets
struct MediaSettings
{
   std::filesystem::path _master_path;
   std::filesystem::path _output_directory;

   bool _make_stills = true;     //!< stills/still_<seconds>s.png and the hero screenshot.png, at full resolution
   bool _make_thumbnail = true;  //!< thumbnail.png, the hero still at the engine's 640 pixel wide view
   bool _make_mp4 = true;        //!< gameplay.mp4, h.264 at full resolution
   bool _make_gif = true;        //!< gameplay.gif, within _gif_megabytes
   bool _make_itch_gif = true;   //!< gameplay_itch.gif, within _itch_megabytes

   std::vector<double> _still_seconds{1.0, 2.0, 3.0, 4.0};
   std::optional<double> _hero_still_seconds;  //!< the still that becomes screenshot.png, the first still when empty

   std::uint32_t _frames_per_second = 20;    //!< of the animations; a gif needs one of valid_gif_frame_rates
   std::optional<double> _start_seconds;     //!< where the animations start in the master
   std::optional<double> _duration_seconds;  //!< how long the animations are, up to the end of the master when empty

   std::optional<std::uint32_t> _gif_width;  //!< the width the gif ladder starts at, the master's width when empty
   double _gif_megabytes = 8.0;
   double _itch_megabytes = 3.0;  //!< itch.io's limit for an uploaded image
   std::uint32_t _video_quality = 90;

   std::optional<std::filesystem::path> _install_directory;  //!< receives the assets the readme shows, e.g. doc/screenshots
};

//! gif frame durations are hundredths of a second, so only these rates play at a steady speed
constexpr std::array<std::uint32_t, 5> valid_gif_frame_rates{50, 25, 20, 10, 5};

//! what the readme references, copied into the install directory; everything else stays in the output directory
constexpr std::array<std::string_view, 3> installed_asset_names{"screenshot.png", "gameplay.gif", "gameplay.mp4"};

//! the master's file name in an output directory
constexpr auto master_file_name = "master.frames";

/// \brief derives the requested assets from the master and reports each one
/// \return a summary, or why the assets could not all be written
[[nodiscard]] BackgroundTask::Result deriveMedia(const MediaSettings& settings, ProgressReport& report);
