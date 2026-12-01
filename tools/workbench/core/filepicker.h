#pragma once

#include <filesystem>
#include <optional>
#include <string>

/// \brief an imgui panel that browses directories and picks a file with one extension
///
/// imgui has no file dialog and the tools should not depend on a platform one, so this lists
/// the current directory's sub-directories and matching files and accepts a typed path as well
class FilePicker
{
public:
   /// \brief whether the picked file is read or written
   enum class Purpose
   {
      Open,  //!< only existing files can be picked
      Save,  //!< a typed path to a file that does not exist yet is picked as well
   };

   /// \param extension the files listed, including the dot and in lowercase, e.g. `.png`;
   ///                  a typed file name without extension gets it appended when saving
   explicit FilePicker(std::string extension, Purpose purpose = Purpose::Open);

   /// \brief draws the picker into the current imgui window
   /// \return the chosen file, once, in the frame it was chosen
   [[nodiscard]] std::optional<std::filesystem::path> draw();

   /// \brief lists the directory of a file and puts the file's path into the typed path
   void showFile(const std::filesystem::path& file);

private:
   void changeDirectory(const std::filesystem::path& directory);
   [[nodiscard]] std::optional<std::filesystem::path> pathToSave(const std::filesystem::path& typed_path) const;

   std::string _extension;  //!< lowercase extension of the listed files, with the dot
   Purpose _purpose;        //!< whether files that do not exist yet can be picked
   std::filesystem::path _directory;
   std::string _typed_path;
};
