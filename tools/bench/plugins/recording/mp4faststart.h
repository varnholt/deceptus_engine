#pragma once

#include <expected>
#include <filesystem>
#include <string>

/// \brief moves the movie header of an mp4 in front of its media data, like ffmpeg's +faststart
///
/// media foundation writes the header ('moov') after the media data ('mdat') because only then
/// does it know where every frame went. a browser then has to load the whole file before it can
/// play the first frame. moving the header to the front shifts the media data by the header's
/// size, so every chunk offset in the header's 'stco' and 'co64' tables is shifted by as much.
/// media foundation's own MF_MPEG4SINK_MOOV_BEFORE_MDAT fails on a file it opens itself and
/// writes a broken file into a stream opened for it, which is why this is done here.
/// \return nothing on success, also when the header is in front already; otherwise why the file
///         could not be rewritten, in which case it is left as it was
[[nodiscard]] std::expected<void, std::string> moveMovieHeaderToFront(const std::filesystem::path& path);
