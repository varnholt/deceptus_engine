#include "texturepackerpanel.h"

#include <cctype>
#include <format>

#include "icons.h"
#include "imgui-SFML.h"
#include "imgui.h"
#include "sidebarlayout.h"
#include "theme.h"
#include "widgets.h"

namespace
{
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
   drawSidebarLayout(default_sidebar_width, log_panel_height, [this]() { drawSettings(); }, [this]() { drawPreview(); });

   drawLog();
}

void TexturePackerPanel::drawSettings()
{
   ImGui::SeparatorText("Texture");
   if (const auto chosen_file = _file_picker.draw())
   {
      loadTexture(*chosen_file);
   }

   ImGui::SeparatorText("Packing");

   const auto current_label = std::format("{0}x{0}", _block_size);
   if (ImGui::BeginCombo("Block size", current_label.c_str()))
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
   if (iconButton(Icon::package, "Pack", ButtonRole::Primary))
   {
      packTexture();
   }
   ImGui::EndDisabled();
   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped("Writes <name>_tiles.png and <name>_tiles.uv next to the texture.");
   ImGui::PopStyleColor();

   ImGui::SeparatorText("Preview");
   ImGui::SliderFloat("Zoom", &_zoom, minimum_zoom, maximum_zoom, "%.2fx", ImGuiSliderFlags_Logarithmic);
}

void TexturePackerPanel::drawPreview()
{
   if (!_preview.has_value())
   {
      drawEmptyState(Icon::tile_grid, "No Texture Loaded", "Pick a texture (PNG) on the left, choose a block size and press Pack.");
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
   // the packer's lines are shared with the command line, so they are capitalised for display only
   auto display_line = line;
   if (!display_line.empty())
   {
      display_line.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(display_line.front())));
   }
   _log_lines.push_back(display_line);
}
