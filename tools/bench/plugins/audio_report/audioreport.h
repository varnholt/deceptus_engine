#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "audiofilemeasurement.h"
#include "backgroundtask.h"

//! music further than this from the target is flagged; the converter's folder normalization
//! leaves music within half of it, so freshly normalized music never shows up
constexpr auto music_target_tolerance_lu = 1.0;

//! an effect whose sample peak reaches this is at full scale: mixed with the music or a second
//! effect it clips
constexpr auto full_scale_peak_dbfs = -0.1;

//! an effect this far below the others of its group is likely a recording at the wrong level;
//! variants of one sound differ by a few decibels on purpose, rarely by more than this
constexpr auto quiet_in_group_threshold_db = 12.0;

/// \brief whether a file is played as music or as a sound effect, which decides what is checked
enum class SoundKind
{
   Music,   //!< in data/music, checked against the loudness target
   Effect,  //!< in data/sounds, checked for full scale peaks and against its group
};

/// \brief what the report found worth a look in one file
struct ReportFlags
{
   std::optional<double> _lu_off_target;         //!< music only: the loudness minus the target, when beyond the tolerance
   bool _is_peaking_at_full_scale = false;       //!< effects only
   std::optional<double> _decibels_below_group;  //!< effects only: when further below the group than the threshold
};

/// \brief one sound file of the game with its measurement and flags
struct ReportEntry
{
   std::filesystem::path _path;  //!< where the file is
   std::string _name;            //!< relative to the data directory, e.g. `sounds/coin.ogg`
   SoundKind _kind = SoundKind::Effect;
   std::string _group;  //!< effects only: the name the variants of one sound share, see effectGroup
   std::expected<AudioFileMeasurement, std::string> _measurement = std::unexpected(std::string{});  //!< or why it was not read
   ReportFlags _flags;
};

/// \brief the group an effect belongs to: its file name without the trailing variant and side
///        markers, the `_<number>`, `_l` and `_r` parts at its end
///
/// `player_footstep_grass_l_0` and `player_footstep_grass_r_2` are both `player_footstep_grass`,
/// `weather_thunder_03` is `weather_thunder`, and `mechanism_cannon_boom_1` stays apart from
/// `mechanism_cannon_1`. a name that is nothing but markers is its own group
[[nodiscard]] std::string effectGroup(std::string_view file_stem);

/// \brief decodes and measures every ogg file in `music` and `sounds` of the data directory, then flags them
[[nodiscard]] std::vector<ReportEntry>
scanSounds(const std::filesystem::path& data_directory, double music_target_lufs, ProgressReport& report);

/// \brief sets the flags of every entry from the measurements, for a new target or a changed file
void flagEntries(std::vector<ReportEntry>& entries, double music_target_lufs);

/// \brief "6.2 LU above the target; peaks at full scale; 14.0 dB below its group", empty without flags
[[nodiscard]] std::string describeFlags(const ReportFlags& flags);

/// \brief whether any flag is set
[[nodiscard]] bool hasFlags(const ReportFlags& flags);

/// \brief which file gets which gain, at what quality, and where the replaced file goes
struct GainChange
{
   std::filesystem::path _path;
   double _decibels = 0.0;
   float _quality = 0.0f;
   std::filesystem::path _backup_directory;
};

/// \brief encodes a file again in place with a gain, within the peak ceiling, and measures it afterwards
/// \return the new measurement, or why the file was left as it was, such as a raising gain on a
///         file that already peaks at the ceiling
[[nodiscard]] std::expected<AudioFileMeasurement, std::string> changeGain(const GainChange& change, ProgressReport& report);
