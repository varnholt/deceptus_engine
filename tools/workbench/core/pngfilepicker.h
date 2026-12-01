#pragma once

#include <filesystem>
#include <optional>
#include <string>

/// \brief an imgui panel that browses directories and picks a png file
///
/// imgui has no file dialog and the tools should not depend on a platform one, so this lists
/// the current directory's sub-directories and png files and accepts a typed path as well
class PngFilePicker
{
public:
   PngFilePicker();

   /// \brief draws the picker into the current imgui window
   /// \return the chosen file, once, in the frame it was chosen
   [[nodiscard]] std::optional<std::filesystem::path> draw();

private:
   void changeDirectory(const std::filesystem::path& directory);

   std::filesystem::path _directory;
   std::string _typed_path;
};
