#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// \brief an imgui panel that browses directories and picks a file with one of the given extensions, or a directory
///
/// imgui has no file dialog and the tools should not depend on a platform one, so this lists
/// the current directory's sub-directories and matching files and accepts a typed path as well
class FilePicker
{
public:
   /// \brief what is picked
   enum class Purpose
   {
      Open,    //!< an existing file
      Save,    //!< a file to write; a typed path to a file that does not exist yet is picked as well
      Folder,  //!< an existing directory; no files are listed and the extension is ignored
   };

   /// \param extension the files listed, including the dot and in lowercase, e.g. `.png`;
   ///                  a typed file name without extension gets it appended when saving
   explicit FilePicker(std::string extension, Purpose purpose = Purpose::Open);

   /// \param extensions the files listed, as above; a typed file name gets the first one appended when saving
   explicit FilePicker(std::vector<std::string> extensions, Purpose purpose = Purpose::Open);

   /// \brief draws the picker into the current imgui window
   /// \return the chosen file or directory, once, in the frame it was chosen
   [[nodiscard]] std::optional<std::filesystem::path> draw();

   /// \brief lists the directory of a file and puts the file's path into the typed path
   void showFile(const std::filesystem::path& file);

   /// \brief lists a directory
   void showDirectory(const std::filesystem::path& directory);

private:
   void changeDirectory(const std::filesystem::path& directory);
   [[nodiscard]] std::optional<std::filesystem::path> pathToSave(const std::filesystem::path& typed_path) const;

   std::vector<std::string> _extensions;  //!< lowercase extensions of the listed files, with the dot
   Purpose _purpose;                      //!< whether files that do not exist yet can be picked
   std::filesystem::path _directory;
   std::string _typed_path;
};
