#include "texturepackerpanel.h"

#include <format>

#include "imgui-SFML.h"
#include "imgui.h"

namespace
{
constexpr auto settings_panel_width = 360.0f;
constexpr auto log_panel_height = 140.0f;
constexpr auto minimum_zoom = 0.05f;
constexpr auto maximum_zoom = 8.0f;

// the first place a block occurs is red, every repetition of it blue, as the qt tool drew them
constexpr auto first_occurrence_colour = IM_COL32(255, 0, 0, 60);
constexpr auto repetition_colour = IM_COL32(0, 0, 255, 60);
}  // namespace

TexturePackerPanel::TexturePackerPanel() : _packer([this](const std::string& line) { log(line); })
{
}

void TexturePackerPanel::draw()
{
   ImGui::BeginChild("settings", {settings_panel_width, -log_panel_height});
   drawSettings();
   ImGui::EndChild();

   ImGui::SameLine();

   ImGui::BeginChild("preview", {0.0f, -log_panel_height}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
   drawPreview();
   ImGui::EndChild();

   drawLog();
}

void TexturePackerPanel::drawSettings()
{
   ImGui::SeparatorText("texture");
   if (const auto chosen_file = _file_picker.draw())
   {
      loadTexture(*chosen_file);
   }

   ImGui::SeparatorText("packing");

   const auto current_label = std::format("{0}x{0}", _block_size);
   if (ImGui::BeginCombo("block size", current_label.c_str()))
   {
      for (const auto block_size : TexturePacker::supported_block_sizes)
      {
         const auto label = std::format("{0}x{0}", block_size);
         if (ImGui::Selectable(label.c_str(), block_size == _block_size))
         {
            _block_size = block_size;
            _packed = false;
         }
      }
      ImGui::EndCombo();
   }

   ImGui::BeginDisabled(!_preview.has_value());
   if (ImGui::Button("pack"))
   {
      packTexture();
   }
   ImGui::EndDisabled();
   ImGui::TextWrapped("writes <name>_tiles.png and <name>_tiles.uv next to the texture");

   ImGui::SeparatorText("preview");
   ImGui::SliderFloat("zoom", &_zoom, minimum_zoom, maximum_zoom, "%.2fx", ImGuiSliderFlags_Logarithmic);
}

void TexturePackerPanel::drawPreview()
{
   if (!_preview.has_value())
   {
      ImGui::TextUnformatted("pick a texture png on the left");
      return;
   }

   const auto top_left = ImGui::GetCursorScreenPos();
   const auto displayed_size = sf::Vector2f(_preview->_texture.getSize()) * _preview->_scale * _zoom;
   ImGui::Image(_preview->_texture, displayed_size);

   if (!_packed)
   {
      return;
   }

   auto* draw_list = ImGui::GetWindowDrawList();
   for (const auto& [checksum, block] : _packer.uniqueBlocks())
   {
      auto colour = first_occurrence_colour;
      for (const auto& rect : block._rects)
      {
         const ImVec2 rect_min{top_left.x + (static_cast<float>(rect._x) * _zoom), top_left.y + (static_cast<float>(rect._y) * _zoom)};
         const ImVec2 rect_max{rect_min.x + (static_cast<float>(rect._w) * _zoom), rect_min.y + (static_cast<float>(rect._h) * _zoom)};
         draw_list->AddRectFilled(rect_min, rect_max, colour);
         draw_list->AddRect(rect_min, rect_max, colour);
         colour = repetition_colour;
      }
   }
}

void TexturePackerPanel::drawLog()
{
   ImGui::BeginChild("log", {0.0f, 0.0f}, ImGuiChildFlags_Borders);
   for (const auto& line : _log_lines)
   {
      ImGui::TextUnformatted(line.c_str());
   }

   if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
   {
      ImGui::SetScrollHereY(1.0f);
   }
   ImGui::EndChild();
}

void TexturePackerPanel::loadTexture(const std::filesystem::path& path)
{
   _packed = false;
   _preview.reset();
   log(std::format("loading {}...", path.string()));

   if (!_packer.load(path))
   {
      log(std::format("unable to load {}", path.string()));
      return;
   }

   _texture_path = path;
   _preview = createPreviewTexture(_packer.sourceImage());
   log(std::format("finished loading {}", path.string()));
}

void TexturePackerPanel::packTexture()
{
   log("detecting empty areas...");
   _packer.setBlockSize(_block_size);
   _packer.pack();
   _packed = true;

   log("creating texture...");
   if (!_packer.writeAtlas(_texture_path.parent_path()))
   {
      log("failed to create a suitable texture; please try smaller block sizes");
   }
}

void TexturePackerPanel::log(const std::string& line)
{
   _log_lines.push_back(line);
}
