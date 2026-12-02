#include "configeditor.h"

#include <array>
#include <charconv>
#include <cstdint>
#include <format>
#include <optional>

#include "icons.h"
#include "imgui.h"
#include "jsontextpatch.h"
#include "widgets.h"

namespace
{
constexpr auto hex_rgb_length = 7;   // "#rrggbb"
constexpr auto hex_rgba_length = 9;  // "#rrggbbaa"
constexpr auto hex_channel_digits = 2;
constexpr auto channel_maximum = 255.0f;
constexpr auto record_list_height_in_lines = 8.0f;

std::string rangeText(const ConfigField& field)
{
   std::string text;
   if (field._minimum.has_value() && field._maximum.has_value())
   {
      text = std::format("{} to {}", *field._minimum, *field._maximum);
   }
   else if (field._minimum.has_value())
   {
      text = std::format("{} {}", field._is_minimum_exclusive ? ">" : ">=", *field._minimum);
   }
   else if (field._maximum.has_value())
   {
      text = std::format("{} {}", field._is_maximum_exclusive ? "<" : "<=", *field._maximum);
   }

   if (!field._unit.empty())
   {
      text += text.empty() ? field._unit : ", " + field._unit;
   }

   return text;
}

std::string helpText(const ConfigField& field)
{
   std::string text = field._is_unused ? "Not read by the game, so changing it has no effect. " : "";
   text += field._help;
   if (!field._default.is_null())
   {
      text += std::format(" Default: {}.", field._default.dump());
   }

   return text;
}

std::optional<std::array<float, 4>> parseHexColour(const std::string& text)
{
   if (((text.size() != hex_rgb_length) && (text.size() != hex_rgba_length)) || (text.front() != '#'))
   {
      return std::nullopt;
   }

   std::array<float, 4> rgba{0.0f, 0.0f, 0.0f, 1.0f};
   const auto channel_count = (text.size() - 1) / hex_channel_digits;
   for (std::size_t channel = 0; channel < channel_count; channel++)
   {
      const auto* first = text.data() + 1 + (channel * hex_channel_digits);
      unsigned int value = 0;
      const auto result = std::from_chars(first, first + hex_channel_digits, value, 16);
      if (result.ec != std::errc{})
      {
         return std::nullopt;
      }

      rgba[channel] = static_cast<float>(value) / channel_maximum;
   }

   return rgba;
}

std::string formatHexColour(const std::array<float, 4>& rgba, bool has_alpha)
{
   const auto channel = [&rgba](std::size_t index) { return static_cast<unsigned int>((rgba[index] * channel_maximum) + 0.5f); };
   auto text = std::format("#{:02x}{:02x}{:02x}", channel(0), channel(1), channel(2));
   if (has_alpha)
   {
      text += std::format("{:02x}", channel(3));
   }

   return text;
}

double numberOrZero(const OrderedJson& value)
{
   return value.is_number() ? value.get<double>() : 0.0;
}
}  // namespace

void ConfigEditor::draw(ConfigDocument& document)
{
   const auto problems = document.problems();
   _rows.begin(document.path().string());
   drawFields(document, problems);
   for (const auto& list : document.schema()._record_lists)
   {
      drawRecordList(document, list, problems);
   }

   drawUndocumentedKeys(document);
   _rows.end();
}

void ConfigEditor::reset()
{
   _selected_records.clear();
   _json_texts.clear();
}

void ConfigEditor::drawFields(ConfigDocument& document, const std::vector<ConfigProblem>& problems)
{
   const std::string* current_group = nullptr;
   for (const auto& field : document.schema()._fields)
   {
      if ((current_group == nullptr) || (*current_group != field._group))
      {
         _rows.groupHeader(field._group);
         current_group = &field._group;
      }

      drawField(document, field, field._key, problems);
   }
}

void ConfigEditor::drawRecordList(ConfigDocument& document, const ConfigRecordList& list, const std::vector<ConfigProblem>& problems)
{
   _rows.groupHeader(list._title);
   if (!list._help.empty())
   {
      drawHint(list._help);
   }

   auto& selected_index = _selected_records[list._key];
   const auto record_count = document.recordCount(list);
   const auto list_height = ImGui::GetTextLineHeightWithSpacing() * record_list_height_in_lines;
   ImGui::PushID(list._key.c_str());
   if (ImGui::BeginListBox("##records", ImVec2(-1.0f, list_height)))
   {
      for (std::size_t index = 0; index < record_count; index++)
      {
         const auto label = std::format("{}##{}", document.recordTitle(list, index), index);
         if (ImGui::Selectable(label.c_str(), index == selected_index))
         {
            selected_index = index;
         }
      }

      ImGui::EndListBox();
   }

   drawRecordButtons(document, list, selected_index);
   ImGui::PopID();

   if (selected_index >= document.recordCount(list))
   {
      return;
   }

   _rows.groupHeader(std::format("{}: {}", list._title, document.recordTitle(list, selected_index)));
   for (const auto& field : list._fields)
   {
      drawField(document, field, document.recordFieldKey(list, selected_index, field), problems);
   }
}

void ConfigEditor::drawRecordButtons(ConfigDocument& document, const ConfigRecordList& list, std::size_t& selected_index)
{
   const auto record_count = document.recordCount(list);
   const auto has_selection = (selected_index < record_count);
   if (iconButton(Icon::add, "Add"))
   {
      document.addRecord(list);
      selected_index = record_count;
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(!has_selection);
   if (iconButton(Icon::remove, "Remove"))
   {
      document.removeRecord(list, selected_index);
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(selected_index == 0);
   if (iconButton(Icon::move_up, "Up"))
   {
      document.moveRecord(list, selected_index, selected_index - 1);
      selected_index--;
   }

   ImGui::EndDisabled();
   ImGui::SameLine();
   ImGui::BeginDisabled((selected_index + 1) >= record_count);
   if (iconButton(Icon::move_down, "Down"))
   {
      document.moveRecord(list, selected_index, selected_index + 1);
      selected_index++;
   }

   ImGui::EndDisabled();
   ImGui::EndDisabled();
}

void ConfigEditor::drawUndocumentedKeys(const ConfigDocument& document)
{
   const auto keys = document.undocumentedKeys();
   if (keys.empty())
   {
      return;
   }

   _rows.groupHeader("Not documented");
   for (const auto& key : keys)
   {
      const auto* value = findJsonValue(document.json(), key);
      const SettingsRowInfo info{
         ._id = key,
         ._label = key,
         ._help = "doc/configuration does not describe this key. It is kept as it is when the file is saved.",
         ._is_dimmed = true,
      };
      _rows.readOnlyRow(info, (value != nullptr) ? value->dump() : std::string{});
   }
}

void ConfigEditor::drawField(
   ConfigDocument& document,
   const ConfigField& field,
   const std::string& key,
   const std::vector<ConfigProblem>& problems
)
{
   const auto* problem = findConfigProblem(problems, key);
   const auto help = helpText(field);
   const auto range = rangeText(field);
   const auto is_present = document.isPresent(key);

   // the group header names the object a key is in, so the row shows the key's own name only
   const auto label = lastPointerToken(field._key);
   const SettingsRowInfo info{
      ._id = key,
      ._label = label,
      ._help = help,
      ._range_text = range,
      ._problem = (problem != nullptr) ? std::string_view{problem->_text} : std::string_view{},
      ._is_dimmed = (!is_present || field._is_unused),
   };

   const auto value = document.value(field, key);
   switch (field._type)
   {
      case ConfigFieldType::Bool:
      {
         auto flag = value.is_boolean() && value.get<bool>();
         if (_rows.boolRow(info, flag))
         {
            document.setValue(key, flag);
         }
         break;
      }
      case ConfigFieldType::Int:
      {
         auto number = value.is_number() ? value.get<std::int64_t>() : std::int64_t{0};
         const auto slider_minimum = static_cast<std::int64_t>(field._slider_minimum);
         const auto slider_maximum = static_cast<std::int64_t>(field._slider_maximum);
         if (_rows.intRow(info, number, slider_minimum, slider_maximum))
         {
            document.setValue(key, number);
         }
         break;
      }
      case ConfigFieldType::Float:
      {
         auto number = numberOrZero(value);
         if (_rows.floatRow(info, number, field._slider_minimum, field._slider_maximum, field._step))
         {
            document.setValue(key, number);
         }
         break;
      }
      case ConfigFieldType::String:
      {
         auto text = value.is_string() ? value.get<std::string>() : std::string{};
         if (_rows.textRow(info, text))
         {
            document.setValue(key, text);
         }
         break;
      }
      case ConfigFieldType::Choice:
      {
         auto text = value.is_string() ? value.get<std::string>() : std::string{};
         if (_rows.choiceRow(info, text, field._choices))
         {
            document.setValue(key, text);
         }
         break;
      }
      case ConfigFieldType::HexColour:
      {
         const auto text = value.is_string() ? value.get<std::string>() : std::string{};
         auto rgba = parseHexColour(text);
         if (!rgba.has_value())
         {
            drawJsonTextField(document, field, key, info);
            break;
         }

         const auto has_alpha = (text.size() == hex_rgba_length);
         if (_rows.colourRow(info, *rgba, has_alpha))
         {
            document.setValue(key, formatHexColour(*rgba, has_alpha));
         }
         break;
      }
      case ConfigFieldType::NumberArray:
      case ConfigFieldType::StringArray:
      case ConfigFieldType::Json:
      {
         drawJsonTextField(document, field, key, info);
         break;
      }
   }
}

void ConfigEditor::drawJsonTextField(
   ConfigDocument& document,
   const ConfigField& field,
   const std::string& key,
   const SettingsRowInfo& info
)
{
   const auto pending = _json_texts.find(key);
   auto text = (pending != _json_texts.end()) ? pending->second : document.value(field, key).dump();
   auto row_info = info;
   if (pending != _json_texts.end())
   {
      row_info._problem = "Not valid json yet; the value is kept until it is";
   }

   if (!_rows.textRow(row_info, text))
   {
      return;
   }

   const auto parsed = OrderedJson::parse(text, nullptr, false);
   if (parsed.is_discarded())
   {
      _json_texts[key] = text;
      return;
   }

   _json_texts.erase(key);
   document.setValue(key, parsed);
}
