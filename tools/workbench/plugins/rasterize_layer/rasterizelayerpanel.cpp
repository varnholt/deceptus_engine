#include "rasterizelayerpanel.h"

#include <format>

#include "imgui-SFML.h"
#include "imgui.h"

#include "icons.h"
#include "layerrasterizer.h"
#include "pathinput.h"
#include "sidebarlayout.h"
#include "theme.h"
#include "widgets.h"

namespace
{
constexpr auto layer_list_height = 260.0f;
constexpr auto minimum_zoom = 0.02f;
constexpr auto maximum_zoom = 8.0f;

// a mid grey keeps both dark and bright tiles readable around their transparent parts
const sf::Color preview_background{128, 128, 128};
}  // namespace

void RasterizeLayerPanel::draw()
{
   drawSidebarLayout(default_sidebar_width, 0.0f, [this]() { drawSettings(); }, [this]() { drawPreview(); });
}

void RasterizeLayerPanel::drawSettings()
{
   ImGui::SeparatorText("Map");
   if (const auto chosen_file = _file_picker.draw())
   {
      loadMap(*chosen_file);
   }

   ImGui::SeparatorText("Layer");
   drawLayerList();

   ImGui::SeparatorText("Preview");
   ImGui::SliderFloat("Zoom", &_zoom, minimum_zoom, maximum_zoom, "%.2fx", ImGuiSliderFlags_Logarithmic);

   ImGui::SeparatorText("Output");
   inputPath("File", _output_path, {._extensions = {".png"}, ._purpose = FilePicker::Purpose::Save});

   ImGui::BeginDisabled(!_rasterized_layer.has_value());
   if (iconButton(Icon::save, "Save", ButtonRole::Primary))
   {
      save();
   }
   ImGui::EndDisabled();

   drawStatusMessage(_status);
}

void RasterizeLayerPanel::drawLayerList()
{
   if (!_map.has_value())
   {
      ImGui::TextDisabled("Pick a map (TMX) above.");
      return;
   }

   ImGui::BeginChild("layers", {0.0f, layer_list_height}, ImGuiChildFlags_Borders);

   const TileLayer* clicked_layer = nullptr;
   for (const auto& layer : _map->_tile_layers)
   {
      if (ImGui::Selectable(layer._name.c_str(), layer._name == _selected_layer_name))
      {
         clicked_layer = &layer;
      }
   }

   ImGui::EndChild();

   // drawing a level-sized layer takes a moment, so it happens once per click rather than per frame
   if (clicked_layer != nullptr)
   {
      rasterize(*clicked_layer);
   }
}

void RasterizeLayerPanel::drawPreview()
{
   if (!_preview.has_value())
   {
      drawEmptyState(Icon::layers, "No Layer Selected", "Pick a map (TMX) and one of its tile layers on the left.");
      return;
   }

   const auto texture_size = sf::Vector2f(_preview->_texture.getSize());
   const auto displayed_size = texture_size * _preview->_scale * _zoom;
   const auto top_left = ImGui::GetCursorScreenPos();

   ImGui::GetWindowDrawList()->AddRectFilled(
      top_left,
      {top_left.x + displayed_size.x, top_left.y + displayed_size.y},
      IM_COL32(preview_background.r, preview_background.g, preview_background.b, 255)
   );

   ImGui::Image(_preview->_texture, displayed_size);
}

void RasterizeLayerPanel::loadMap(const std::filesystem::path& path)
{
   auto map = loadTileMapFile(path);
   if (!map.has_value())
   {
      _status = StatusMessage::error(map.error());
      return;
   }

   _map_path = path;
   _map = std::move(*map);
   _selected_layer_name.clear();
   _rasterized_layer.reset();
   _preview.reset();
   _status = StatusMessage::information(
      std::format("{} tile layers, {} x {} tiles.", _map->_tile_layers.size(), _map->_size_in_tiles.x, _map->_size_in_tiles.y)
   );
}

void RasterizeLayerPanel::rasterize(const TileLayer& layer)
{
   _selected_layer_name = layer._name;
   _output_path = (_map_path.parent_path() / (layer._name + ".png")).string();

   auto rasterized = rasterizeLayer(*_map, layer);
   if (!rasterized.has_value())
   {
      _rasterized_layer.reset();
      _preview.reset();
      _status = StatusMessage::error(rasterized.error());
      return;
   }

   _status =
      StatusMessage::information(std::format("Drew {} tiles ({} unique).", rasterized->_drawn_tile_count, rasterized->_unique_tile_count));
   if (layer._has_pixel_offset)
   {
      _status._text += " The layer's pixel offset is not applied.";
   }

   _rasterized_layer = std::move(rasterized->_image);
   _preview = createPreviewTexture(*_rasterized_layer);
   if (!_preview.has_value())
   {
      _status._text += " The preview does not fit into a texture.";
   }
}

void RasterizeLayerPanel::save()
{
   const std::filesystem::path output_path = _output_path;
   _status = _rasterized_layer->saveToFile(output_path) ? StatusMessage::success("Saved " + output_path.string())
                                                        : StatusMessage::error("Could not write " + output_path.string());
}
