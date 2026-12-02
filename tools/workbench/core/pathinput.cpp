#include "pathinput.h"

#include <optional>

#include "imgui.h"

#include "directorysearch.h"
#include "icons.h"
#include "textinput.h"
#include "widgets.h"

namespace
{
constexpr auto picker_popup = "path picker";
constexpr auto picker_width = 520.0f;

// only one picker is open at a time, so one instance serves every path field; it is created when
// a field's browse button opens it, starting where that field's path points
std::optional<FilePicker> open_picker;

std::filesystem::path resolve(const std::string& path, const PathInputOptions& options)
{
   const std::filesystem::path typed_path = path;
   if (typed_path.is_absolute() || options._relative_to.empty())
   {
      return typed_path;
   }

   return options._relative_to / typed_path;
}

std::string toStoredPath(const std::filesystem::path& picked_path, const PathInputOptions& options)
{
   if (options._relative_to.empty())
   {
      return picked_path.string();
   }

   std::error_code error;
   const auto relative_path = std::filesystem::relative(picked_path, options._relative_to, error);
   const auto is_inside = !error && !relative_path.empty() && (*relative_path.begin() != "..");
   return is_inside ? relative_path.generic_string() : picked_path.string();
}

void openPicker(const std::string& path, const PathInputOptions& options)
{
   auto& picker = open_picker.emplace(options._extensions, options._purpose);

   const auto current_path = resolve(path, options);
   std::error_code error;
   if (path.empty())
   {
      if (!options._relative_to.empty())
      {
         picker.showDirectory(options._relative_to);
      }
   }
   else if (std::filesystem::is_directory(current_path, error))
   {
      picker.showDirectory(current_path);
   }
   else if (std::filesystem::is_directory(current_path.parent_path(), error))
   {
      picker.showFile(current_path);
   }

   ImGui::OpenPopup(picker_popup);
}
}  // namespace

bool inputPath(const char* label, std::string& path, const PathInputOptions& options)
{
   ImGui::PushID(label);

   const auto spacing = ImGui::GetStyle().ItemInnerSpacing.x;
   ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - ImGui::GetFrameHeight() - spacing);
   auto is_changed = inputText("##path", path);

   ImGui::SameLine(0.0f, spacing);
   const auto tooltip = (options._purpose == FilePicker::Purpose::Folder) ? "Choose a folder" : "Choose a file";
   if (iconOnlyButton("browse", Icon::open, tooltip))
   {
      openPicker(path, options);
   }

   ImGui::SameLine(0.0f, spacing);
   ImGui::TextUnformatted(label);

   ImGui::SetNextWindowSize({picker_width, 0.0f});
   if (ImGui::BeginPopup(picker_popup))
   {
      if (open_picker.has_value())
      {
         if (const auto picked_path = open_picker->draw())
         {
            path = toStoredPath(*picked_path, options);
            is_changed = true;
            ImGui::CloseCurrentPopup();
         }
      }
      ImGui::EndPopup();
   }

   ImGui::PopID();
   return is_changed;
}

std::filesystem::path gameDirectory()
{
   const auto data_directory = findDataDirectory();
   return data_directory.has_value() ? data_directory->parent_path() : std::filesystem::path{};
}
