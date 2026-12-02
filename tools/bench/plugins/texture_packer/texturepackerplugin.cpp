#include "texturepackerplugin.h"

#include <algorithm>
#include <iostream>
#include <optional>
#include <string>

#include "commandline.h"
#include "icons.h"
#include "numberparsing.h"
#include "toolname.h"

namespace
{
enum ExitCode
{
   exit_code_unreadable_input = 2,
   exit_code_packing_failed = 3,
};

std::optional<int> parseBlockSize(const std::string& text)
{
   const auto block_size = parseNumber<int>(text);

   if (
      !block_size.has_value() ||
      (std::ranges::find(TexturePacker::supported_block_sizes, *block_size) == TexturePacker::supported_block_sizes.end())
   )
   {
      return std::nullopt;
   }

   return block_size;
}
}  // namespace

std::string_view TexturePackerPlugin::commandName() const
{
   return "packtexture";
}

std::string_view TexturePackerPlugin::title() const
{
   return "Texture Packer";
}

std::string_view TexturePackerPlugin::category() const
{
   return "art";
}

std::string_view TexturePackerPlugin::description() const
{
   return "Strips empty blocks from a large texture and folds identical ones into an atlas plus uv file.";
}

char16_t TexturePackerPlugin::icon() const
{
   return Icon::tile_grid;
}

void TexturePackerPlugin::drawUi()
{
   _panel.draw();
}

int TexturePackerPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto input_path = command_line.optionValue("input", "i");
   if (!input_path.has_value())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   auto block_size = TexturePacker::default_block_size;
   if (const auto size_text = command_line.optionValue("size", "s"))
   {
      const auto parsed_size = parseBlockSize(*size_text);
      if (!parsed_size.has_value())
      {
         std::cerr << "[!] bad value for size parameter" << std::endl;
         printUsage();
         return exit_code_bad_arguments;
      }
      block_size = *parsed_size;
   }

   TexturePacker packer([](const std::string& line) { std::cout << "[x] " << line << std::endl; });
   if (!packer.load(*input_path))
   {
      std::cerr << "[!] unable to load file: " << *input_path << std::endl;
      return exit_code_unreadable_input;
   }

   packer.setBlockSize(block_size);
   packer.pack();
   return packer.writeAtlas(std::filesystem::current_path()) ? exit_code_success : exit_code_packing_failed;
}

void TexturePackerPlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " packtexture --input=<texture.png> [--size=<block size>]\n"
                "\n"
                "writes <texture>_tiles.png and <texture>_tiles.uv into the current directory\n"
                "\n"
                "options:\n"
                "  -i, --input <file>      texture to pack\n"
                "  -s, --size <pixels>     block size: 16, 24, 32, 64, 128, 256, 512 or 1024 (default 512)\n";
}
