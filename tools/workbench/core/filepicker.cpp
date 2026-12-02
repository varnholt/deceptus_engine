#include "filepicker.h"

#include <algorithm>
#include <cctype>
#include <utility>
#include <vector>

#include "imgui.h"

#include "icons.h"
#include "textinput.h"
#include "theme.h"
#include "widgets.h"

namespace
{
constexpr auto listing_height = 220.0f;

struct DirectoryListing
{
   std::vector<std::filesystem::path> _directories;
   std::vector<std::filesystem::path> _matching_files;
};

std::string toLowercase(std::string text)
{
   std::ranges::transform(text, text.begin(), [](auto character) { return static_cast<char>(std::tolower(character)); });
   return text;
}

bool hasOneOfExtensions(const std::filesystem::directory_entry& entry, const std::vector<std::string>& extensions)
{
   return entry.is_regular_file() && std::ranges::contains(extensions, toLowercase(entry.path().extension().string()));
}

/// \param extensions the files listed; none lists no files
DirectoryListing listDirectory(const std::filesystem::path& directory, const std::vector<std::string>& extensions)
{
   DirectoryListing listing;
   std::error_code error;

   for (const auto& entry : std::filesystem::directory_iterator(directory, error))
   {
      if (entry.is_directory())
      {
         listing._directories.push_back(entry.path());
      }
      else if (hasOneOfExtensions(entry, extensions))
      {
         listing._matching_files.push_back(entry.path());
      }
   }

   std::ranges::sort(listing._directories);
   std::ranges::sort(listing._matching_files);
   return listing;
}
}  // namespace

FilePicker::FilePicker(std::string extension, Purpose purpose) : FilePicker(std::vector{std::move(extension)}, purpose)
{
}

FilePicker::FilePicker(std::vector<std::string> extensions, Purpose purpose)
    : _extensions((purpose == Purpose::Folder) ? std::vector<std::string>{} : std::move(extensions)), _purpose(purpose)
{
   changeDirectory(std::filesystem::current_path());
}

void FilePicker::showDirectory(const std::filesystem::path& directory)
{
   changeDirectory(directory);
}

void FilePicker::changeDirectory(const std::filesystem::path& directory)
{
   _directory = std::filesystem::absolute(directory).lexically_normal();
   _typed_path = _directory.string();
}

void FilePicker::showFile(const std::filesystem::path& file)
{
   const auto absolute_file = std::filesystem::absolute(file).lexically_normal();
   changeDirectory(absolute_file.parent_path());
   _typed_path = absolute_file.string();
}

std::optional<std::filesystem::path> FilePicker::pathToSave(const std::filesystem::path& typed_path) const
{
   if (!typed_path.has_filename())
   {
      return std::nullopt;
   }

   // a bare file name lands in the listed directory, not in the workbench's working directory
   auto path_to_save = typed_path.is_absolute() ? typed_path : (_directory / typed_path);
   if (!path_to_save.has_extension() && !_extensions.empty())
   {
      path_to_save += _extensions.front();
   }

   return path_to_save;
}

std::optional<std::filesystem::path> FilePicker::draw()
{
   std::optional<std::filesystem::path> chosen_file;

   const auto entered = inputText("Path", _typed_path, ImGuiInputTextFlags_EnterReturnsTrue);

   if (entered)
   {
      const std::filesystem::path typed_path = _typed_path;
      if (std::filesystem::is_directory(typed_path))
      {
         changeDirectory(typed_path);
      }
      else if ((_purpose != Purpose::Folder) && std::filesystem::is_regular_file(typed_path))
      {
         chosen_file = typed_path;
      }
      else if (_purpose == Purpose::Save)
      {
         chosen_file = pathToSave(typed_path);
      }
   }

   // the listing is rebuilt every frame on purpose: it is a handful of entries and stays current
   // while files are written next to it
   const auto listing = listDirectory(_directory, _extensions);

   ImGui::BeginChild("listing", {0.0f, listing_height}, ImGuiChildFlags_Borders);

   if (
      _directory.has_parent_path() && (_directory.parent_path() != _directory) &&
      ImGui::Selectable((iconText(Icon::parent_folder) + "  ..").c_str())
   )
   {
      changeDirectory(_directory.parent_path());
   }

   for (const auto& directory : listing._directories)
   {
      const auto label = iconText(Icon::folder) + "  " + directory.filename().string();
      if (ImGui::Selectable(label.c_str()))
      {
         changeDirectory(directory);
      }
   }

   for (const auto& matching_file : listing._matching_files)
   {
      const auto file_icon = (matching_file.extension() == ".png") ? Icon::image : Icon::document;
      if (ImGui::Selectable((iconText(file_icon) + "  " + matching_file.filename().string()).c_str()))
      {
         chosen_file = matching_file;
      }
   }

   ImGui::EndChild();

   if ((_purpose == Purpose::Folder) && iconButton(Icon::apply, "Use This Folder", ButtonRole::Primary))
   {
      chosen_file = _directory;
   }

   return chosen_file;
}
