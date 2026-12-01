#pragma once

#include <SFML/Graphics/Image.hpp>

#include <filesystem>
#include <optional>
#include <string>

#include "filepicker.h"
#include "normalmapgenerator.h"
#include "previewtexture.h"
#include "widgets.h"

/// \brief pick a tile atlas, tune its normal map while watching it, save it next to the atlas
class NormalMapPanel
{
public:
   void draw();

private:
   void drawSettings();
   void drawPreview();
   void loadDiffuse(const std::filesystem::path& path);
   void regenerate();
   void save();

   FilePicker _file_picker{".png"};
   NormalMapSettings _settings;
   std::filesystem::path _diffuse_path;
   std::optional<sf::Image> _diffuse;
   std::optional<sf::Image> _normal_map;
   std::optional<PreviewTexture> _diffuse_preview;
   std::optional<PreviewTexture> _normal_map_preview;
   bool _show_diffuse = false;  //!< the preview shows the atlas instead of its normal map
   float _zoom = 1.0f;
   StatusMessage _status;
};
