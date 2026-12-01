#include "pngfilepicker.h"

#include <algorithm>
#include <vector>

#include "imgui.h"

namespace
{
constexpr auto typed_path_capacity = 1024;
constexpr auto listing_height = 220.0f;

struct DirectoryListing
{
   std::vector<std::filesystem::path> _directories;
   std::vector<std::filesystem::path> _png_files;
};

bool isPngFile(const std::filesystem::directory_entry& entry)
{
   auto extension = entry.path().extension().string();
   std::ranges::transform(extension, extension.begin(), [](auto character) { return static_cast<char>(std::tolower(character)); });
   return entry.is_regular_file() && (extension == ".png");
}

DirectoryListing listDirectory(const std::filesystem::path& directory)
{
   DirectoryListing listing;
   std::error_code error;

   for (const auto& entry : std::filesystem::directory_iterator(directory, error))
   {
      if (entry.is_directory())
      {
         listing._directories.push_back(entry.path());
      }
      else if (isPngFile(entry))
      {
         listing._png_files.push_back(entry.path());
      }
   }

   std::ranges::sort(listing._directories);
   std::ranges::sort(listing._png_files);
   return listing;
}
}  // namespace

PngFilePicker::PngFilePicker()
{
   changeDirectory(std::filesystem::current_path());
}

void PngFilePicker::changeDirectory(const std::filesystem::path& directory)
{
   _directory = std::filesystem::absolute(directory).lexically_normal();
   _typed_path = _directory.string();
}

std::optional<std::filesystem::path> PngFilePicker::draw()
{
   std::optional<std::filesystem::path> chosen_file;

   _typed_path.resize(typed_path_capacity);
   const auto entered = ImGui::InputText("path", _typed_path.data(), _typed_path.size(), ImGuiInputTextFlags_EnterReturnsTrue);
   _typed_path.resize(_typed_path.find('\0'));

   if (entered)
   {
      const std::filesystem::path typed_path = _typed_path;
      if (std::filesystem::is_directory(typed_path))
      {
         changeDirectory(typed_path);
      }
      else if (std::filesystem::is_regular_file(typed_path))
      {
         chosen_file = typed_path;
      }
   }

   // the listing is rebuilt every frame on purpose: it is a handful of entries and stays current
   // while files are written next to it
   const auto listing = listDirectory(_directory);

   ImGui::BeginChild("listing", {0.0f, listing_height}, ImGuiChildFlags_Borders);

   if (_directory.has_parent_path() && (_directory.parent_path() != _directory) && ImGui::Selectable("[..]"))
   {
      changeDirectory(_directory.parent_path());
   }

   for (const auto& directory : listing._directories)
   {
      const auto label = "[" + directory.filename().string() + "]";
      if (ImGui::Selectable(label.c_str()))
      {
         changeDirectory(directory);
      }
   }

   for (const auto& png_file : listing._png_files)
   {
      if (ImGui::Selectable(png_file.filename().string().c_str()))
      {
         chosen_file = png_file;
      }
   }

   ImGui::EndChild();
   return chosen_file;
}
