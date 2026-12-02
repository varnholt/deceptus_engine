#pragma once

#include <filesystem>

#include "backgroundtask.h"
#include "musicconversion.h"

//! music this close to the target keeps its file; every re-encoding of a lossy file costs a
//! little quality, more than half a loudness unit is worth
constexpr auto normalization_tolerance_lu = 0.5;

/// \brief which folder of ogg files is brought to which loudness, and where the replaced files go
struct FolderNormalizationRequest
{
   std::filesystem::path _folder;
   double _target_lufs = default_loudness_target_lufs;
   float _quality = default_music_quality;   //!< of the files that are encoded again
   std::filesystem::path _backup_directory;  //!< every replaced file is copied below it first
};

/// \brief re-encodes every ogg file of the folder that is more than normalization_tolerance_lu off
///        the target, in place, and reports each file's loudness before and after
///
/// a file the peak ceiling keeps from reaching the target is left alone once it is as loud as the
/// ceiling allows, so running it again changes nothing
[[nodiscard]] TaskSummary normalizeFolder(const FolderNormalizationRequest& request, ProgressReport& report);
