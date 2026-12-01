#pragma once

#include <SFML/Graphics/Image.hpp>

#include <filesystem>
#include <optional>
#include <string>

#include "filepicker.h"
#include "previewtexture.h"
#include "tilemapfile.h"
#include "widgets.h"

/// \brief pick a tmx map and one of its tile layers, look at the layer drawn, save it as png
class RasterizeLayerPanel
{
public:
   void draw();

private:
   void drawSettings();
   void drawLayerList();
   void drawPreview();
   void loadMap(const std::filesystem::path& path);
   void rasterize(const TileLayer& layer);
   void save();

   FilePicker _file_picker{".tmx"};
   std::filesystem::path _map_path;
   std::optional<TileMapFile> _map;
   std::string _selected_layer_name;
   std::optional<sf::Image> _rasterized_layer;
   std::optional<PreviewTexture> _preview;
   std::string _output_path;  //!< editable, defaults to `<layer name>.png` next to the map
   float _zoom = 1.0f;
   StatusMessage _status;
};
