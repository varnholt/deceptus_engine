#include "ambientocclusionpanel.h"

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
constexpr auto maximum_softness = 24.0f;
constexpr auto maximum_alpha = 255;

// the preview is drawn over a light background so the black shadow stays readable
const sf::Color preview_background{200, 200, 200};

// the window saves next to the layer, wherever it was picked from
std::filesystem::path aoOutputPath(const std::filesystem::path& layer_path)
{
   return layer_path.parent_path() / ambientOcclusionFileName(layer_path);
}
}  // namespace

void AmbientOcclusionPanel::draw()
{
   drawSidebarLayout(default_sidebar_width, 0.0f, [this]() { drawSettings(); }, [this]() { drawPreview(); });
}

void AmbientOcclusionPanel::drawSettings()
{
   ImGui::SeparatorText("Layer");
   if (const auto chosen_file = _file_picker.draw())
   {
      loadLayer(*chosen_file);
   }

   ImGui::SeparatorText("Occlusion");

   auto shadow_alpha = static_cast<int>(_settings._shadow_alpha);
   if (ImGui::SliderInt("Amount", &shadow_alpha, 0, maximum_alpha))
   {
      _settings._shadow_alpha = static_cast<std::uint8_t>(shadow_alpha);
   }

   // blurring a level-sized layer takes a moment, so it reruns when a slider is let go
   const auto amount_released = ImGui::IsItemDeactivatedAfterEdit();
   ImGui::SliderFloat("Softness", &_settings._softness, 0.0f, maximum_softness, "%.2f px");
   const auto softness_released = ImGui::IsItemDeactivatedAfterEdit();

   if (amount_released || softness_released)
   {
      regenerate();
   }

   if (iconButton(Icon::reset, "Reset to Defaults"))
   {
      _settings = {};
      regenerate();
   }

   ImGui::SeparatorText("Preview");
   ImGui::Checkbox("Show layer underneath", &_show_layer);
   ImGui::SliderFloat("Zoom", &_zoom, minimum_zoom, maximum_zoom, "%.2fx", ImGuiSliderFlags_Logarithmic);

   ImGui::SeparatorText("Output");
   ImGui::BeginDisabled(!_occlusion.has_value());
   if (iconButton(Icon::save, "Save", ButtonRole::Primary))
   {
      save();
   }
   ImGui::EndDisabled();

   if (!_layer_path.empty())
   {
      ImGui::TextWrapped("%s", aoOutputPath(_layer_path).string().c_str());
   }

   drawStatusMessage(_status);
}

void AmbientOcclusionPanel::drawPreview()
{
   if (!_occlusion_preview.has_value())
   {
      drawEmptyState(Icon::shading, "No Layer Loaded", "Pick a rasterized level layer (PNG) on the left.");
      return;
   }

   const auto texture_size = sf::Vector2f(_occlusion_preview->_texture.getSize());
   const auto displayed_size = texture_size * _occlusion_preview->_scale * _zoom;
   const auto top_left = ImGui::GetCursorScreenPos();

   ImGui::GetWindowDrawList()->AddRectFilled(
      top_left,
      {top_left.x + displayed_size.x, top_left.y + displayed_size.y},
      IM_COL32(preview_background.r, preview_background.g, preview_background.b, 255)
   );

   if (_show_layer && _layer_preview.has_value())
   {
      ImGui::Image(_layer_preview->_texture, displayed_size);
      ImGui::SetCursorScreenPos(top_left);
   }

   ImGui::Image(_occlusion_preview->_texture, displayed_size);
}

void AmbientOcclusionPanel::loadLayer(const std::filesystem::path& path)
{
   sf::Image layer;
   if (!layer.loadFromFile(path))
   {
      _status = StatusMessage::error("Could not read " + path.string());
      return;
   }

   _layer_path = path;
   _layer = std::move(layer);
   _layer_preview = createPreviewTexture(*_layer);
   regenerate();
}

void AmbientOcclusionPanel::regenerate()
{
   if (!_layer.has_value())
   {
      return;
   }

   _occlusion = generateAmbientOcclusion(*_layer, _settings);
   _occlusion_preview = createPreviewTexture(*_occlusion);
   _status = _occlusion_preview.has_value() ? StatusMessage{} : StatusMessage::error("The preview does not fit into a texture.");
}

void AmbientOcclusionPanel::save()
{
   const auto output_path = aoOutputPath(_layer_path);
   _status = _occlusion->saveToFile(output_path) ? StatusMessage::success("Saved " + output_path.string())
                                                 : StatusMessage::error("Could not write " + output_path.string());
}
