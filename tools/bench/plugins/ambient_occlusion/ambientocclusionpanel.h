#pragma once

#include <SFML/Graphics/Image.hpp>

#include <filesystem>
#include <optional>
#include <string>

#include "ambientocclusion.h"
#include "filepicker.h"
#include "previewtexture.h"
#include "widgets.h"

/// \brief pick a level layer, tune the occlusion while watching it, save it
class AmbientOcclusionPanel
{
public:
   void draw();

private:
   void drawSettings();
   void drawPreview();
   void loadLayer(const std::filesystem::path& path);
   void regenerate();
   void save();

   FilePicker _file_picker{".png"};
   AmbientOcclusionSettings _settings;
   std::filesystem::path _layer_path;
   std::optional<sf::Image> _layer;
   std::optional<sf::Image> _occlusion;
   std::optional<PreviewTexture> _layer_preview;
   std::optional<PreviewTexture> _occlusion_preview;
   bool _show_layer = true;
   float _zoom = 1.0f;
   StatusMessage _status;
};
