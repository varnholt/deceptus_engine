#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "filepicker.h"

/// \brief what a path field offers in its picker and how it stores the picked path
struct PathInputOptions
{
   std::vector<std::string> _extensions;  //!< of the files listed, with the dot, e.g. `.png`; the first is appended when saving
   FilePicker::Purpose _purpose = FilePicker::Purpose::Open;  //!< an existing file, a file to write, or a directory
   std::filesystem::path _relative_to;  //!< when set, a picked path inside it is stored relative to it, with forward slashes
};

/// \brief a text field for a path with a browse button that opens a picker next to it
/// \return true when the path was typed or picked this frame
bool inputPath(const char* label, std::string& path, const PathInputOptions& options);

/// \brief the directory holding the game's `data` directory, which data file paths such as
///        `data/sprites/player.png` are relative to; empty when there is no data directory
[[nodiscard]] std::filesystem::path gameDirectory();
