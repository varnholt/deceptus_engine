#include "normalmappanel.h"

#include <algorithm>

#include "icons.h"
#include "imgui-SFML.h"
#include "imgui.h"
#include "sidebarlayout.h"
#include "theme.h"
#include "widgets.h"

namespace
{
constexpr auto minimum_zoom = 0.05f;
constexpr auto maximum_zoom = 8.0f;
constexpr auto minimum_tile_size = 1;
constexpr auto maximum_detail_gain = 30.0;
constexpr auto maximum_bevel_gain = 1000.0;
constexpr auto minimum_gain = 0.0;

// the engine looks for this name next to the tileset image
constexpr auto normal_map_suffix = "_normals";

// a mid grey keeps both dark and bright pixels readable around the transparent parts
const sf::Color preview_background{128, 128, 128};

std::filesystem::path normalMapOutputPath(const std::filesystem::path& diffuse_path)
{
   return normalMapPath(diffuse_path, diffuse_path.parent_path(), normal_map_suffix);
}
}  // namespace

void NormalMapPanel::draw()
{
   drawSidebarLayout(default_sidebar_width, 0.0f, [this]() { drawSettings(); }, [this]() { drawPreview(); });
}

void NormalMapPanel::drawSettings()
{
   ImGui::SeparatorText("Tile Atlas");
   if (const auto chosen_file = _file_picker.draw())
   {
      loadDiffuse(*chosen_file);
   }

   ImGui::SeparatorText("Normals");

   auto tile_size = static_cast<int>(_settings._tile_size);
   if (ImGui::InputInt("Tile size", &tile_size, 1, 0, ImGuiInputTextFlags_EnterReturnsTrue))
   {
      _settings._tile_size = static_cast<std::uint32_t>(std::max(tile_size, minimum_tile_size));
      regenerate();
   }

   // a whole atlas takes a moment, so it is generated again when a slider is let go
   ImGui::SliderScalar("Detail gain", ImGuiDataType_Double, &_settings._detail_gain, &minimum_gain, &maximum_detail_gain, "%.2f");
   const auto detail_released = ImGui::IsItemDeactivatedAfterEdit();
   ImGui::SliderScalar("Bevel gain", ImGuiDataType_Double, &_settings._bevel_gain, &minimum_gain, &maximum_bevel_gain, "%.1f");
   const auto bevel_released = ImGui::IsItemDeactivatedAfterEdit();

   if (detail_released || bevel_released)
   {
      regenerate();
   }

   if (iconButton(Icon::reset, "Reset to Defaults"))
   {
      _settings = {};
      regenerate();
   }

   ImGui::SeparatorText("Preview");
   ImGui::Checkbox("Show atlas instead", &_show_diffuse);
   ImGui::SliderFloat("Zoom", &_zoom, minimum_zoom, maximum_zoom, "%.2fx", ImGuiSliderFlags_Logarithmic);

   ImGui::SeparatorText("Output");
   ImGui::BeginDisabled(!_normal_map.has_value());
   if (iconButton(Icon::save, "Save", ButtonRole::Primary))
   {
      save();
   }
   ImGui::EndDisabled();

   if (!_diffuse_path.empty())
   {
      ImGui::TextWrapped("%s", normalMapOutputPath(_diffuse_path).string().c_str());
   }

   drawStatusMessage(_status);
}

void NormalMapPanel::drawPreview()
{
   const auto& preview = _show_diffuse ? _diffuse_preview : _normal_map_preview;
   if (!preview.has_value())
   {
      drawEmptyState(Icon::lighting, "No Tile Atlas Loaded", "Pick a tile atlas (PNG) on the left.");
      return;
   }

   const auto texture_size = sf::Vector2f(preview->_texture.getSize());
   const auto displayed_size = texture_size * preview->_scale * _zoom;
   const auto top_left = ImGui::GetCursorScreenPos();

   ImGui::GetWindowDrawList()->AddRectFilled(
      top_left,
      {top_left.x + displayed_size.x, top_left.y + displayed_size.y},
      IM_COL32(preview_background.r, preview_background.g, preview_background.b, 255)
   );

   ImGui::Image(preview->_texture, displayed_size);
}

void NormalMapPanel::loadDiffuse(const std::filesystem::path& path)
{
   sf::Image diffuse;
   if (!diffuse.loadFromFile(path))
   {
      _status = StatusMessage::error("Could not read " + path.string());
      return;
   }

   _diffuse_path = path;
   _diffuse = std::move(diffuse);
   _diffuse_preview = createPreviewTexture(*_diffuse);
   regenerate();
}

void NormalMapPanel::regenerate()
{
   if (!_diffuse.has_value())
   {
      return;
   }

   auto normal_map = generateNormalMap(*_diffuse, _settings);
   if (!normal_map.has_value())
   {
      _normal_map.reset();
      _normal_map_preview.reset();
      _status = StatusMessage::error(normal_map.error());
      return;
   }

   _normal_map = std::move(*normal_map);
   _normal_map_preview = createPreviewTexture(*_normal_map);
   _status = _normal_map_preview.has_value() ? StatusMessage{} : StatusMessage::error("The preview does not fit into a texture.");
}

void NormalMapPanel::save()
{
   const auto output_path = normalMapOutputPath(_diffuse_path);
   _status = _normal_map->saveToFile(output_path) ? StatusMessage::success("Saved " + output_path.string())
                                                  : StatusMessage::error("Could not write " + output_path.string());
}
