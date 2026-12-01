#include "flowfieldplugin.h"

#include <cmath>
#include <iostream>

#include "imgui-SFML.h"
#include "imgui.h"

#include "commandline.h"
#include "icons.h"
#include "numberparsing.h"
#include "sidebarlayout.h"
#include "textinput.h"
#include "theme.h"
#include "widgets.h"

namespace
{
constexpr auto minimum_size = 16;
constexpr auto maximum_size = 2048;
constexpr auto preview_extent = 512.0f;

// one arrow every this many preview pixels, enough to read the field without hiding it
constexpr auto arrow_spacing = 32.0f;
constexpr auto arrow_length = 12.0f;
constexpr auto arrow_colour = IM_COL32(255, 255, 255, 220);
constexpr auto arrow_head_radius = 2.0f;
constexpr auto channel_maximum = 255.0f;

enum ExitCode
{
   exit_code_unwritable_output = 2,
};

std::optional<int> parseSize(const std::string& text)
{
   const auto size = parseNumber<int>(text);

   if (!size.has_value() || (*size < minimum_size) || (*size > maximum_size))
   {
      return std::nullopt;
   }

   return size;
}

/// reads the encoded direction back from the image, the way the dust shader does
ImVec2 decodeDirection(const sf::Color& pixel)
{
   const auto decode = [](std::uint8_t channel) { return ((static_cast<float>(channel) / channel_maximum) * 2.0f) - 1.0f; };
   return {decode(pixel.r), decode(pixel.g)};
}
}  // namespace

std::string_view FlowFieldPlugin::commandName() const
{
   return "flowfield";
}

std::string_view FlowFieldPlugin::title() const
{
   return "Flow Field";
}

std::string_view FlowFieldPlugin::category() const
{
   return "effects";
}

std::string_view FlowFieldPlugin::description() const
{
   return "Generates the flow field textures that steer the dust particles.";
}

char16_t FlowFieldPlugin::icon() const
{
   return Icon::circulation;
}

void FlowFieldPlugin::drawUi()
{
   if (!_field.has_value())
   {
      regenerate();
   }

   drawSidebarLayout(default_sidebar_width, 0.0f, [this]() { drawSettings(); }, [this]() { drawPreview(); });
}

void FlowFieldPlugin::drawSettings()
{
   ImGui::SeparatorText("Field");

   for (const auto& [shape, name] : flow_field_shape_names)
   {
      const std::string label{name};
      if (ImGui::RadioButton(label.c_str(), _shape == shape))
      {
         _shape = shape;
         regenerate();
      }
   }

   ImGui::SliderInt("Size", &_size, minimum_size, maximum_size, "%d px");
   if (ImGui::IsItemDeactivatedAfterEdit())
   {
      regenerate();
   }

   ImGui::SeparatorText("Preview");
   ImGui::Checkbox("Show arrows", &_show_arrows);

   ImGui::SeparatorText("Output");
   inputText("File", _output_path);

   if (iconButton(Icon::save, "Save", ButtonRole::Primary))
   {
      _status = _field->saveToFile(_output_path) ? StatusMessage::success("Saved " + _output_path)
                                                 : StatusMessage::error("Could not write " + _output_path);
   }

   drawStatusMessage(_status);
}

void FlowFieldPlugin::drawPreview()
{
   if (!_preview.has_value())
   {
      return;
   }

   const auto top_left = ImGui::GetCursorScreenPos();
   ImGui::Image(_preview->_texture, {preview_extent, preview_extent});

   if (!_show_arrows)
   {
      return;
   }

   auto* draw_list = ImGui::GetWindowDrawList();
   const auto pixels_per_preview_pixel = static_cast<float>(_size) / preview_extent;

   for (auto y = arrow_spacing / 2.0f; y < preview_extent; y += arrow_spacing)
   {
      for (auto x = arrow_spacing / 2.0f; x < preview_extent; x += arrow_spacing)
      {
         const sf::Vector2u pixel_position{
            static_cast<unsigned int>(x * pixels_per_preview_pixel), static_cast<unsigned int>(y * pixels_per_preview_pixel)
         };
         const auto direction = decodeDirection(_field->getPixel(pixel_position));

         const ImVec2 start{top_left.x + x, top_left.y + y};
         const ImVec2 end{start.x + (direction.x * arrow_length), start.y + (direction.y * arrow_length)};
         draw_list->AddLine(start, end, arrow_colour);
         draw_list->AddCircleFilled(end, arrow_head_radius, arrow_colour);
      }
   }
}

void FlowFieldPlugin::regenerate()
{
   _field = generateFlowField(_shape, static_cast<unsigned int>(_size));
   _preview = createPreviewTexture(*_field);
}

int FlowFieldPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto& positional_arguments = command_line.positionalArguments();
   const auto shape = flowFieldShapeFromName(command_line.optionValue("shape", "t").value_or("spiral"));
   const auto size = parseSize(command_line.optionValue("size", "s").value_or("256"));

   if (positional_arguments.empty() || !shape.has_value() || !size.has_value())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const auto& output_path = positional_arguments.front();
   if (!generateFlowField(*shape, static_cast<unsigned int>(*size)).saveToFile(output_path))
   {
      std::cerr << "[!] unable to write file: " << output_path << std::endl;
      return exit_code_unwritable_output;
   }

   std::cout << "[x] written flow field to: " << output_path << std::endl;
   return exit_code_success;
}

void FlowFieldPlugin::printUsage() const
{
   std::cout << "usage: workbench flowfield [options] <output.png>\n"
                "\n"
                "options:\n"
                "  -t, --shape <name>      gradient, swirl or spiral (default spiral)\n"
                "  -s, --size <pixels>     width and height, 16..2048 (default 256)\n"
                "\n"
                "data/effects/flowfield_vortex.png is the default spiral at 256 pixels\n";
}
