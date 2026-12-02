#include "mediaderivation.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <map>
#include <ranges>

#include "gifencoder.h"
#include "imagescaling.h"
#include "masterfile.h"
#include "mp4encoder.h"
#include "mp4faststart.h"

namespace
{
constexpr auto bytes_per_megabyte = 1024.0 * 1024.0;
constexpr auto centiseconds_per_second = 100u;

// the engine's view; tile art holds no detail beyond it, but text and shaders do, so it is the
// thumbnail size and the gif's last resort rather than a default
constexpr auto native_view_width = 640u;

// gif palettes hold 2^bits colours, one of them the transparent one
constexpr auto full_palette_bits = 8;
constexpr auto reduced_palette_bits = 7;
constexpr auto small_palette_bits = 6;

using Image = sf::Image;
using FrameHandler = std::function<std::expected<void, std::string>(const Image& frame)>;

/// \brief one rung of the gif quality ladder
struct QualityStep
{
   std::uint32_t _width = 0;
   std::uint32_t _frames_per_second = 0;
   std::int32_t _palette_bits = full_palette_bits;

   [[nodiscard]] auto operator<=>(const QualityStep&) const = default;

   [[nodiscard]] std::string describe(std::uint32_t master_width) const
   {
      const auto width_text = (_width == master_width) ? std::string{"native"} : std::format("{}px", _width);
      return std::format("{} @ {} fps, {} colours", width_text, _frames_per_second, 1u << _palette_bits);
   }
};

//! the sizes of the gifs encoded so far, by their settings
using GifSizes = std::map<QualityStep, std::uintmax_t>;

/// \brief the part of the master the animations are made of, in master frames
struct FrameWindow
{
   std::uint32_t _first_frame = 0;
   std::uint32_t _end_frame = 0;  //!< one past the last frame
};

std::string formatSize(const std::filesystem::path& path)
{
   std::error_code error;
   const auto byte_count = std::filesystem::file_size(path, error);
   return error ? std::string{"size unknown"} : std::format("{:.2f} MB", static_cast<double>(byte_count) / bytes_per_megabyte);
}

std::uint32_t frameIndexAt(double seconds, const MasterHeader& header)
{
   const auto frame_index = std::lround(std::max(seconds, 0.0) * header._frames_per_second);
   return std::min(static_cast<std::uint32_t>(frame_index), header._frame_count - 1);
}

FrameWindow animationWindow(const MediaSettings& settings, const MasterHeader& header)
{
   const auto first_frame = settings._start_seconds.has_value() ? frameIndexAt(*settings._start_seconds, header) : 0u;
   auto end_frame = header._frame_count;
   if (settings._duration_seconds.has_value())
   {
      const auto frame_count = static_cast<std::uint32_t>(std::lround(*settings._duration_seconds * header._frames_per_second));
      end_frame = std::min(end_frame, first_frame + frame_count);
   }

   return {._first_frame = first_frame, ._end_frame = end_frame};
}

/// \brief the master frames an animation at a lower frame rate shows, each the one nearest its time
std::vector<std::uint32_t> sampledFrames(const FrameWindow& window, std::uint32_t master_frames_per_second, std::uint32_t frames_per_second)
{
   const auto rate = std::min(frames_per_second, master_frames_per_second);
   const auto output_count = ((window._end_frame - window._first_frame) * rate) / master_frames_per_second;

   std::vector<std::uint32_t> frame_indices;
   for (auto output_index = 0u; output_index < output_count; output_index++)
   {
      const auto offset = ((2 * output_index * master_frames_per_second) + rate) / (2 * rate);
      frame_indices.push_back(window._first_frame + offset);
   }
   return frame_indices;
}

/// \brief reads the master from its start and hands the frames at the given indices to the handler
std::expected<void, std::string> forEachFrame(
   const std::filesystem::path& master_path,
   const std::vector<std::uint32_t>& frame_indices,
   ProgressReport& report,
   const FrameHandler& handle_frame
)
{
   auto reader = MasterReader::open(master_path);
   if (!reader.has_value())
   {
      return std::unexpected(reader.error());
   }

   Image frame;
   for (auto position = 0u; position < frame_indices.size(); position++)
   {
      // frames depend on the ones before, so a frame is only reached by decoding everything up to it
      while ((*reader)->nextFrameIndex() <= frame_indices[position])
      {
         auto next_frame = (*reader)->readFrame();
         if (!next_frame.has_value())
         {
            return std::unexpected(next_frame.error());
         }
         frame = std::move(*next_frame);
      }

      if (report.isStopRequested())
      {
         return std::unexpected(std::string{"stopped"});
      }

      if (const auto handled = handle_frame(frame); !handled)
      {
         return handled;
      }

      report.setFraction(static_cast<float>(position + 1) / static_cast<float>(frame_indices.size()));
   }

   return {};
}

std::expected<void, std::string> saveImage(const Image& image, const std::filesystem::path& path, ProgressReport& report)
{
   if (!image.saveToFile(path))
   {
      return std::unexpected("Could not write " + path.string());
   }

   report.addLine(std::format("    {} ({})", path.filename().string(), formatSize(path)));
   return {};
}

std::filesystem::path stillPath(const std::filesystem::path& output_directory, double seconds)
{
   return output_directory / "stills" / std::format("still_{}s.png", seconds);
}

/// \brief the stills, the hero screenshot and the thumbnail, in one pass over the master
std::expected<void, std::string> deriveStills(const MediaSettings& settings, const MasterHeader& header, ProgressReport& report)
{
   const auto hero_seconds = settings._hero_still_seconds.value_or(settings._still_seconds.empty() ? 0.0 : settings._still_seconds.front());

   // several outputs can come from one frame, so the paths are gathered per frame index
   std::map<std::uint32_t, std::vector<std::filesystem::path>> full_size_paths;
   std::optional<std::uint32_t> thumbnail_frame;

   if (settings._make_stills)
   {
      std::filesystem::create_directories(settings._output_directory / "stills");
      for (const auto seconds : settings._still_seconds)
      {
         full_size_paths[frameIndexAt(seconds, header)].push_back(stillPath(settings._output_directory, seconds));
      }
      full_size_paths[frameIndexAt(hero_seconds, header)].push_back(settings._output_directory / "screenshot.png");
   }

   if (settings._make_thumbnail)
   {
      thumbnail_frame = frameIndexAt(hero_seconds, header);
   }

   std::vector<std::uint32_t> frame_indices;
   std::ranges::copy(full_size_paths | std::views::keys, std::back_inserter(frame_indices));
   if (thumbnail_frame.has_value())
   {
      frame_indices.push_back(*thumbnail_frame);
   }
   std::ranges::sort(frame_indices);
   const auto duplicates = std::ranges::unique(frame_indices);
   frame_indices.erase(duplicates.begin(), duplicates.end());

   if (frame_indices.empty())
   {
      return {};
   }

   report.addLine(std::format("stills, the hero image from {}s", hero_seconds));

   auto next_position = 0u;
   return forEachFrame(
      settings._master_path,
      frame_indices,
      report,
      [&](const Image& frame) -> std::expected<void, std::string>
      {
         const auto frame_index = frame_indices[next_position++];
         if (const auto paths = full_size_paths.find(frame_index); paths != full_size_paths.end())
         {
            for (const auto& path : paths->second)
            {
               if (const auto saved = saveImage(frame, path, report); !saved)
               {
                  return saved;
               }
            }
         }

         if (thumbnail_frame == frame_index)
         {
            const auto thumbnail = scaleByArea(frame, scaledSize(frame.getSize(), native_view_width));
            return saveImage(thumbnail, settings._output_directory / "thumbnail.png", report);
         }

         return {};
      }
   );
}

std::expected<void, std::string> deriveMp4(const MediaSettings& settings, const MasterHeader& header, ProgressReport& report)
{
   const auto path = settings._output_directory / "gameplay.mp4";

   // h.264 subsamples colour in 2x2 blocks, so an odd width or height loses its last pixel
   const sf::Vector2u frame_size{header._width & ~1u, header._height & ~1u};
   const auto frames_per_second = std::min(settings._frames_per_second, header._frames_per_second);

   auto encoder =
      Mp4Encoder::create(path, {._frame_size = frame_size, ._frames_per_second = frames_per_second, ._quality = settings._video_quality});
   if (!encoder.has_value())
   {
      return std::unexpected(encoder.error());
   }

   const auto frame_indices = sampledFrames(animationWindow(settings, header), header._frames_per_second, frames_per_second);
   const auto encoded = forEachFrame(
      settings._master_path, frame_indices, report, [&](const Image& frame) { return (*encoder)->addFrame(cropImage(frame, frame_size)); }
   );
   if (!encoded)
   {
      return encoded;
   }

   if (const auto finished = (*encoder)->finish(); !finished)
   {
      return finished;
   }

   if (const auto rearranged = moveMovieHeaderToFront(path); !rearranged)
   {
      return rearranged;
   }

   report.addLine(std::format("gameplay.mp4, {}x{} @ {} fps ({})", frame_size.x, frame_size.y, frames_per_second, formatSize(path)));
   return {};
}

std::uint32_t nextLowerGifFrameRate(std::uint32_t frames_per_second)
{
   const auto lower_rate = std::ranges::find_if(valid_gif_frame_rates, [&](auto rate) { return (rate * 2) <= frames_per_second; });
   return (lower_rate != valid_gif_frame_rates.end()) ? *lower_rate : frames_per_second;
}

/// \brief the gif settings to try, best first
///
/// palette size goes first because it shows least, then the frame rate, and only when neither is
/// enough does the width drop to the engine's view. ffmpeg's palettes of 256, 192 and 128 colours
/// become 256, 128 and 64 here, since gif-h's palettes are powers of two
std::vector<QualityStep> qualityLadder(std::uint32_t frames_per_second, std::uint32_t start_width)
{
   const auto halved_rate = nextLowerGifFrameRate(frames_per_second);
   const auto has_lower_rate = (halved_rate != frames_per_second);

   std::vector<QualityStep> ladder{
      {start_width, frames_per_second, full_palette_bits},
      {start_width, frames_per_second, reduced_palette_bits},
   };
   if (has_lower_rate)
   {
      ladder.push_back({start_width, halved_rate, full_palette_bits});
      ladder.push_back({start_width, halved_rate, reduced_palette_bits});
   }

   if (start_width <= native_view_width)
   {
      return ladder;
   }

   ladder.push_back({native_view_width, frames_per_second, full_palette_bits});
   ladder.push_back({native_view_width, frames_per_second, reduced_palette_bits});
   ladder.push_back({native_view_width, frames_per_second, small_palette_bits});
   if (has_lower_rate)
   {
      ladder.push_back({native_view_width, halved_rate, reduced_palette_bits});
      ladder.push_back({native_view_width, halved_rate, small_palette_bits});

      const auto quartered_rate = nextLowerGifFrameRate(halved_rate);
      if (quartered_rate != halved_rate)
      {
         ladder.push_back({native_view_width, quartered_rate, small_palette_bits});
      }
   }

   return ladder;
}

std::expected<void, std::string> encodeGif(
   const MediaSettings& settings,
   const MasterHeader& header,
   const QualityStep& step,
   const std::filesystem::path& path,
   ProgressReport& report
)
{
   const auto frame_size = scaledSize({header._width, header._height}, step._width);
   auto encoder = GifEncoder::create(
      path,
      {._frame_size = frame_size,
       ._frame_duration_centiseconds = centiseconds_per_second / step._frames_per_second,
       ._palette_bit_depth = step._palette_bits}
   );
   if (!encoder.has_value())
   {
      return std::unexpected(encoder.error());
   }

   const auto frame_indices = sampledFrames(animationWindow(settings, header), header._frames_per_second, step._frames_per_second);
   const auto encoded = forEachFrame(
      settings._master_path,
      frame_indices,
      report,
      [&](const Image& frame) -> std::expected<void, std::string>
      {
         (*encoder)->addFrame(scaleByArea(frame, frame_size));
         return {};
      }
   );
   if (!encoded)
   {
      return encoded;
   }

   return (*encoder)->finish();
}

/// \brief walks down the quality ladder until the gif fits the budget, keeping the smallest attempt
///
/// the readme and the itch.io gif climb down the same ladder, so a rung the first gif already
/// found too large for the second one's budget is skipped; the last rung is always encoded, so
/// there is a gif even when nothing fits
std::expected<void, std::string> deriveGifWithinBudget(
   const MediaSettings& settings,
   const MasterHeader& header,
   const std::filesystem::path& path,
   double budget_megabytes,
   GifSizes& known_sizes,
   ProgressReport& report
)
{
   report.addLine(std::format("{}, budget {:.2f} MB", path.filename().string(), budget_megabytes));

   const auto budget_bytes = static_cast<std::uintmax_t>(budget_megabytes * bytes_per_megabyte);
   const auto start_width = std::min(settings._gif_width.value_or(header._width), header._width);
   auto attempt_path = path;
   attempt_path.replace_extension(".attempt.gif");

   std::optional<std::uintmax_t> smallest_size;
   const auto ladder = qualityLadder(settings._frames_per_second, start_width);
   for (const auto& step : ladder)
   {
      const auto known_size = known_sizes.find(step);
      const auto is_last_step = (&step == &ladder.back());
      if ((known_size != known_sizes.end()) && (known_size->second > budget_bytes) && !is_last_step)
      {
         report.addLine(
            std::format(
               "    {} ... skipped, {:.2f} MB before",
               step.describe(header._width),
               static_cast<double>(known_size->second) / bytes_per_megabyte
            )
         );
         continue;
      }

      if (const auto encoded = encodeGif(settings, header, step, attempt_path, report); !encoded)
      {
         return encoded;
      }

      const auto size = std::filesystem::file_size(attempt_path);
      known_sizes[step] = size;
      report.addLine(std::format("    {} ... {}", step.describe(header._width), formatSize(attempt_path)));

      if (!smallest_size.has_value() || (size < *smallest_size))
      {
         std::filesystem::rename(attempt_path, path);
         smallest_size = size;
      }

      if (size <= budget_bytes)
      {
         break;
      }
   }

   std::error_code ignored_error;
   std::filesystem::remove(attempt_path, ignored_error);

   if (smallest_size.has_value() && (*smallest_size > budget_bytes))
   {
      report.addLine(
         std::format("    warning: could not reach {:.2f} MB, keeping the smallest attempt", budget_megabytes), LogLine::Level::Warning
      );
   }

   return {};
}

void installAssets(const MediaSettings& settings, ProgressReport& report)
{
   const auto& install_directory = *settings._install_directory;
   report.addLine(std::format("installing into {}", install_directory.string()));

   for (const auto asset_name : installed_asset_names)
   {
      const auto source_path = settings._output_directory / asset_name;
      if (!std::filesystem::exists(source_path))
      {
         report.addLine(std::format("    skipped {}, it was not produced", asset_name));
         continue;
      }

      std::filesystem::copy_file(source_path, install_directory / asset_name, std::filesystem::copy_options::overwrite_existing);
      report.addLine(std::format("    {} ({})", asset_name, formatSize(source_path)));
   }
}

std::expected<void, std::string> validateSettings(const MediaSettings& settings, const MasterHeader& header)
{
   const auto makes_gif = settings._make_gif || settings._make_itch_gif;
   if (makes_gif && !std::ranges::contains(valid_gif_frame_rates, settings._frames_per_second))
   {
      return std::unexpected(std::format("a gif cannot play {} fps steadily; pick 50, 25, 20, 10 or 5", settings._frames_per_second));
   }

   if (settings._frames_per_second == 0)
   {
      return std::unexpected(std::string{"the animation frame rate must be above 0"});
   }

   if (header._frame_count == 0)
   {
      return std::unexpected(std::string{"the master holds no frames"});
   }

   const auto window = animationWindow(settings, header);
   if (window._end_frame <= window._first_frame)
   {
      return std::unexpected(std::string{"the animation window lies outside the master"});
   }

   return {};
}

std::expected<void, std::string> deriveAll(const MediaSettings& settings, const MasterHeader& header, ProgressReport& report)
{
   if (const auto derived = deriveStills(settings, header, report); !derived)
   {
      return derived;
   }

   if (settings._make_mp4)
   {
      if (const auto derived = deriveMp4(settings, header, report); !derived)
      {
         return derived;
      }
   }

   GifSizes known_gif_sizes;
   if (settings._make_gif)
   {
      const auto derived = deriveGifWithinBudget(
         settings, header, settings._output_directory / "gameplay.gif", settings._gif_megabytes, known_gif_sizes, report
      );
      if (!derived)
      {
         return derived;
      }
   }

   if (settings._make_itch_gif)
   {
      const auto derived = deriveGifWithinBudget(
         settings, header, settings._output_directory / "gameplay_itch.gif", settings._itch_megabytes, known_gif_sizes, report
      );
      if (!derived)
      {
         return derived;
      }
   }

   if (settings._install_directory.has_value())
   {
      installAssets(settings, report);
   }

   return {};
}
}  // namespace

TaskSummary deriveMedia(const MediaSettings& settings, ProgressReport& report)
{
   const auto reader = MasterReader::open(settings._master_path);
   if (!reader.has_value())
   {
      return std::unexpected(reader.error());
   }

   const auto header = (*reader)->header();
   report.addLine(
      std::format(
         "master: {}, {}x{}, {} frames at {} fps ({})",
         settings._master_path.string(),
         header._width,
         header._height,
         header._frame_count,
         header._frames_per_second,
         formatSize(settings._master_path)
      )
   );

   if (const auto valid = validateSettings(settings, header); !valid)
   {
      return std::unexpected(valid.error());
   }

   // a full disk or a file held open by a viewer ends up here rather than ending the workbench
   try
   {
      std::filesystem::create_directories(settings._output_directory);
      if (const auto derived = deriveAll(settings, header, report); !derived)
      {
         return std::unexpected(derived.error());
      }
   }
   catch (const std::filesystem::filesystem_error& error)
   {
      return std::unexpected(std::string{error.what()});
   }

   return std::format("The assets are in {}.", settings._output_directory.string());
}
