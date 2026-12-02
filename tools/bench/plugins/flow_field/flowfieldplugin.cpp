#include "flowfieldplugin.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

#include "imgui-SFML.h"
#include "imgui.h"

#include "commandline.h"
#include "icons.h"
#include "numberparsing.h"
#include "pathinput.h"
#include "sidebarlayout.h"
#include "textinput.h"
#include "theme.h"
#include "toolname.h"

namespace
{
constexpr auto minimum_size = 16;
constexpr auto maximum_size = 2048;
constexpr auto default_size = 256;
constexpr auto preview_extent = 384.0f;
constexpr auto editor_height_ratio = 0.45f;
constexpr auto default_preset_name = "spiral";

// one arrow every this many preview pixels, enough to read the field without hiding it
constexpr auto arrow_spacing = 24.0f;
constexpr auto arrow_length = 10.0f;
constexpr auto arrow_colour = IM_COL32(255, 255, 255, 220);
constexpr auto arrow_head_radius = 2.0f;
constexpr auto channel_maximum = 255.0f;

enum ExitCode
{
   exit_code_unreadable_script = 2,
   exit_code_script_failed = 3,
   exit_code_unwritable_output = 4,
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

std::optional<std::string> readTextFile(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return std::nullopt;
   }

   return std::string{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::string_view presetScript(std::string_view name)
{
   const auto preset = std::ranges::find(flow_field_presets, name, &FlowFieldPreset::_name);
   return (preset != flow_field_presets.end()) ? preset->_script : std::string_view{};
}

/// reads the encoded direction back from the image, the way the dust shader does
ImVec2 decodeDirection(const sf::Color& pixel)
{
   const auto decode = [](std::uint8_t channel) { return ((static_cast<float>(channel) / channel_maximum) * 2.0f) - 1.0f; };
   return {decode(pixel.r), decode(pixel.g)};
}
}  // namespace

FlowFieldPlugin::FlowFieldPlugin() : _script(presetScript(default_preset_name))
{
}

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
   return "art";
}

std::string_view FlowFieldPlugin::description() const
{
   return "Turns a small Lua script into a flow field texture that steers the dust particles.";
}

char16_t FlowFieldPlugin::icon() const
{
   return Icon::circulation;
}

void FlowFieldPlugin::drawUi()
{
   if (!_is_generated)
   {
      _is_generated = true;
      regenerate();
   }

   drawSidebarLayout(default_sidebar_width, 0.0f, [this]() { drawSettings(); }, [this]() { drawEditorAndPreview(); });
}

void FlowFieldPlugin::drawSettings()
{
   ImGui::SeparatorText("Script");
   if (const auto chosen_file = _script_picker.draw())
   {
      loadScript(*chosen_file);
   }

   if (ImGui::BeginCombo("Preset", "Load a preset..."))
   {
      for (const auto& preset : flow_field_presets)
      {
         const std::string name{preset._name};
         if (ImGui::Selectable(name.c_str()))
         {
            _script = preset._script;
            regenerate();
         }
      }
      ImGui::EndCombo();
   }

   inputPath("Script file", _script_path, {._extensions = {".lua"}, ._purpose = FilePicker::Purpose::Save});
   ImGui::BeginDisabled(_script_path.empty());
   if (iconButton(Icon::save, "Save Script"))
   {
      saveScript();
   }
   ImGui::EndDisabled();

   ImGui::SeparatorText("Field");
   ImGui::SliderInt("Size", &_size, minimum_size, maximum_size, "%d px");
   if (ImGui::IsItemDeactivatedAfterEdit())
   {
      regenerate();
   }
   ImGui::Checkbox("Show arrows", &_show_arrows);

   ImGui::SeparatorText("Output");
   inputPath("File", _output_path, {._extensions = {".png"}, ._purpose = FilePicker::Purpose::Save});
   ImGui::BeginDisabled(!_field.has_value());
   if (iconButton(Icon::save, "Save Texture"))
   {
      saveTexture();
   }
   ImGui::EndDisabled();

   drawStatusMessage(_status);
}

void FlowFieldPlugin::drawEditorAndPreview()
{
   const auto editor_height = ImGui::GetContentRegionAvail().y * editor_height_ratio;

   ImGui::PushFont(toolFonts()._code);
   inputTextMultiline("##script", _script, {-1.0f, editor_height}, ImGuiInputTextFlags_AllowTabInput);
   ImGui::PopFont();

   const auto apply_shortcut = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Enter);
   if (iconButton(Icon::play, "Apply", ButtonRole::Primary) || apply_shortcut)
   {
      regenerate();
   }
   ImGui::SameLine();
   ImGui::TextDisabled("Ctrl+Enter. The script defines flow(x, y) for x and y from -1 to 1 and returns a direction.");

   ImGui::Spacing();
   drawPreview();
}

void FlowFieldPlugin::drawPreview()
{
   if (!_preview.has_value())
   {
      drawEmptyState(Icon::circulation, "No Field Yet", "Fix the script and press Apply.");
      return;
   }

   const auto top_left = ImGui::GetCursorScreenPos();
   ImGui::Image(_preview->_texture, {preview_extent, preview_extent});

   if (!_show_arrows)
   {
      return;
   }

   auto* draw_list = ImGui::GetWindowDrawList();
   const auto pixels_per_preview_pixel = static_cast<float>(_field->getSize().x) / preview_extent;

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

void FlowFieldPlugin::loadScript(const std::filesystem::path& path)
{
   const auto script = readTextFile(path);
   if (!script.has_value())
   {
      _status = StatusMessage::error("Could not read " + path.string());
      return;
   }

   _script = *script;
   _script_path = path.string();
   regenerate();
}

void FlowFieldPlugin::saveScript()
{
   std::ofstream file(_script_path, std::ios::binary);
   file << _script;
   _status = file ? StatusMessage::success("Saved " + _script_path) : StatusMessage::error("Could not write " + _script_path);
}

void FlowFieldPlugin::saveTexture()
{
   _status = _field->saveToFile(_output_path) ? StatusMessage::success("Saved " + _output_path)
                                              : StatusMessage::error("Could not write " + _output_path);
}

void FlowFieldPlugin::regenerate()
{
   auto field = generateFlowField(_script, static_cast<unsigned int>(_size));
   if (!field.has_value())
   {
      // the last good field stays on screen while the script is being fixed
      _status = StatusMessage::error(field.error());
      return;
   }

   _field = std::move(*field);
   _preview = createPreviewTexture(*_field);
   _status = {};
}

int FlowFieldPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto& positional_arguments = command_line.positionalArguments();
   const auto size = parseSize(command_line.optionValue("size", "s").value_or(std::to_string(default_size)));
   const auto script_path = command_line.optionValue("script", "f");
   const auto preset_name = command_line.optionValue("preset", "p").value_or(default_preset_name);

   if (positional_arguments.empty() || !size.has_value() || (!script_path.has_value() && presetScript(preset_name).empty()))
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   std::string script{presetScript(preset_name)};
   if (script_path.has_value())
   {
      const auto script_text = readTextFile(*script_path);
      if (!script_text.has_value())
      {
         std::cerr << "[!] unable to read script: " << *script_path << std::endl;
         return exit_code_unreadable_script;
      }
      script = *script_text;
   }

   const auto field = generateFlowField(script, static_cast<unsigned int>(*size));
   if (!field.has_value())
   {
      std::cerr << "[!] " << field.error() << std::endl;
      return exit_code_script_failed;
   }

   const auto& output_path = positional_arguments.front();
   if (!field->saveToFile(output_path))
   {
      std::cerr << "[!] unable to write file: " << output_path << std::endl;
      return exit_code_unwritable_output;
   }

   std::cout << "[x] written flow field to: " << output_path << std::endl;
   return exit_code_success;
}

void FlowFieldPlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " flowfield [options] <output.png>\n"
                "\n"
                "options:\n"
                "  -f, --script <file.lua>  lua script defining flow(x, y), see below\n"
                "  -p, --preset <name>      gradient, swirl or spiral when no script is given (default spiral)\n"
                "  -s, --size <pixels>      width and height, 16..2048 (default 256)\n"
                "\n"
                "flow(x, y) is called for every pixel with x and y from -1 to 1 and returns the\n"
                "direction there as two numbers; only lua's base and math libraries are available.\n"
                "data/effects/flowfield_vortex.png is the spiral preset at 256 pixels.\n";
}
