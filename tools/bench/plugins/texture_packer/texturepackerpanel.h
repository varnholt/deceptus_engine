#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "filepicker.h"
#include "previewtexture.h"
#include "texturepacker.h"

/// \brief pick a texture and a block size, pack it, see which blocks were folded together
class TexturePackerPanel
{
public:
   TexturePackerPanel();
   void draw();

private:
   void drawSettings();
   void drawPreview();
   void drawLog();
   void loadTexture(const std::filesystem::path& path);
   void packTexture();
   void log(const std::string& line);

   FilePicker _file_picker{".png"};
   TexturePacker _packer;
   std::filesystem::path _texture_path;
   std::optional<PreviewTexture> _preview;
   int _block_size = TexturePacker::default_block_size;
   bool _packed = false;
   float _zoom = 1.0f;
   std::vector<std::string> _log_lines;
};
