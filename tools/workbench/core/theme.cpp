#include "theme.h"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <vector>

#include "imgui.h"

#include "icons.h"
#include "utf8.h"

namespace
{
constexpr auto body_font_size = 17.0f;
constexpr auto heading_font_size = 26.0f;
constexpr auto code_font_size = 16.0f;
constexpr auto merged_icon_offset_ratio = 0.12f;

// windows 11 ships segoe fluent icons, windows 10 its predecessor with the same code points
constexpr std::array<const char*, 2> icon_font_files{"SegoeIcons.ttf", "segmdl2.ttf"};

// japanese windows fonts in order of preference; the first face of each collection is the regular one
constexpr std::array<const char*, 3> cjk_font_files{"YuGothR.ttc", "meiryo.ttc", "msgothic.ttc"};

// the latin characters every atlas holds, imgui's default range
constexpr ImWchar first_latin_code_point = 0x0020;
constexpr ImWchar last_latin_code_point = 0x00FF;

// imgui stores characters as 16 bit values, so it cannot draw anything beyond the basic multilingual plane
constexpr char32_t last_drawable_code_point = 0xFFFF;

struct Palette
{
   ImVec4 _background;
   ImVec4 _panel;
   ImVec4 _frame;
   ImVec4 _frame_hovered;
   ImVec4 _frame_active;
   ImVec4 _border;
   ImVec4 _text;
   ImVec4 _text_dim;
   ImVec4 _accent;
   ImVec4 _accent_hovered;
   ImVec4 _accent_muted;
   ImVec4 _accent_faint;
   ImVec4 _success;
   ImVec4 _warning;
   ImVec4 _error;
};

// both are a slightly blue grey with one warm accent, the colour of the game's torch light; the
// light palette darkens the accent so it keeps its contrast on white
constexpr Palette dark_palette{
   {0.106f, 0.114f, 0.133f, 1.0f},
   {0.133f, 0.145f, 0.169f, 1.0f},
   {0.169f, 0.184f, 0.216f, 1.0f},
   {0.212f, 0.231f, 0.271f, 1.0f},
   {0.251f, 0.275f, 0.322f, 1.0f},
   {0.224f, 0.243f, 0.282f, 1.0f},
   {0.902f, 0.906f, 0.918f, 1.0f},
   {0.580f, 0.604f, 0.651f, 1.0f},
   {0.851f, 0.643f, 0.255f, 1.0f},
   {0.910f, 0.718f, 0.341f, 1.0f},
   {0.851f, 0.643f, 0.255f, 0.28f},
   {0.851f, 0.643f, 0.255f, 0.16f},
   {0.455f, 0.784f, 0.502f, 1.0f},
   {0.949f, 0.776f, 0.400f, 1.0f},
   {0.906f, 0.427f, 0.392f, 1.0f},
};

constexpr Palette light_palette{
   {0.953f, 0.957f, 0.965f, 1.0f},
   {1.000f, 1.000f, 1.000f, 1.0f},
   {0.910f, 0.918f, 0.933f, 1.0f},
   {0.867f, 0.882f, 0.906f, 1.0f},
   {0.820f, 0.839f, 0.871f, 1.0f},
   {0.816f, 0.835f, 0.863f, 1.0f},
   {0.122f, 0.137f, 0.157f, 1.0f},
   {0.420f, 0.447f, 0.502f, 1.0f},
   {0.718f, 0.475f, 0.122f, 1.0f},
   {0.784f, 0.541f, 0.180f, 1.0f},
   {0.718f, 0.475f, 0.122f, 0.24f},
   {0.718f, 0.475f, 0.122f, 0.12f},
   {0.184f, 0.545f, 0.267f, 1.0f},
   {0.659f, 0.443f, 0.020f, 1.0f},
   {0.776f, 0.204f, 0.176f, 1.0f},
};

const Palette* current_palette = &dark_palette;

std::filesystem::path windowsFontDirectory()
{
   const auto* windows_directory = std::getenv("WINDIR");
   return std::filesystem::path{(windows_directory != nullptr) ? windows_directory : "C:\\Windows"} / "Fonts";
}

/// \param glyph_ranges imgui's default latin ranges when null
ImFont* addFontIfPresent(const std::filesystem::path& path, float size, const ImWchar* glyph_ranges = nullptr)
{
   if (!std::filesystem::is_regular_file(path))
   {
      return nullptr;
   }

   return ImGui::GetIO().Fonts->AddFontFromFileTTF(path.string().c_str(), size, nullptr, glyph_ranges);
}

// imgui reads the glyph ranges when it builds the atlas, after the fonts were added, so the
// ranges and the fonts that use them live for the whole run
std::vector<ImWchar> icon_glyph_ranges;
std::vector<ImWchar> text_glyph_ranges;
std::vector<ImWchar> requested_glyph_ranges;
WorkbenchFonts loaded_fonts;

std::set<ImWchar> requested_code_points;
bool has_unbuilt_glyph_requests = false;

/// \brief imgui's pairs of first and last code point for the given characters, terminated by zero
std::vector<ImWchar> createGlyphRanges(const std::set<ImWchar>& code_points)
{
   std::vector<ImWchar> ranges;
   for (const auto code_point : code_points)
   {
      const auto extends_last_range = !ranges.empty() && ((ranges.back() + 1) == code_point);
      if (extends_last_range)
      {
         ranges.back() = code_point;
      }
      else
      {
         ranges.push_back(code_point);
         ranges.push_back(code_point);
      }
   }
   ranges.push_back(0);
   return ranges;
}

/// \brief the latin range plus every requested character; segoe ui provides the ones it has
std::vector<ImWchar> createTextGlyphRanges()
{
   std::vector<ImWchar> ranges{first_latin_code_point, last_latin_code_point};
   const auto requested_ranges = createGlyphRanges(requested_code_points);
   ranges.insert(ranges.end(), requested_ranges.begin(), requested_ranges.end());
   return ranges;
}

/// \brief merges a japanese font into the font added just before, for the requested characters
/// that font lacks; imgui never replaces a glyph a merged font already has
void addRequestedGlyphFallback(const std::filesystem::path& font_directory, float size)
{
   if (requested_code_points.empty())
   {
      return;
   }

   ImFontConfig config;
   config.MergeMode = true;
   for (const auto* file_name : cjk_font_files)
   {
      const auto path = font_directory / file_name;
      if (std::filesystem::is_regular_file(path))
      {
         ImGui::GetIO().Fonts->AddFontFromFileTTF(path.string().c_str(), size, &config, requested_glyph_ranges.data());
         return;
      }
   }
}

std::vector<ImWchar> createIconGlyphRanges()
{
   // imgui takes pairs of first and last code point, terminated by zero
   std::vector<ImWchar> ranges;
   for (const auto code_point : Icon::all_icons)
   {
      ranges.push_back(static_cast<ImWchar>(code_point));
      ranges.push_back(static_cast<ImWchar>(code_point));
   }
   ranges.push_back(0);
   return ranges;
}

/// \param merge true adds the icons to the font added just before, so they can go inline in text
ImFont* addIconFont(const std::filesystem::path& font_directory, float size, const std::vector<ImWchar>& glyph_ranges, bool merge)
{
   ImFontConfig config;
   config.MergeMode = merge;

   // icon glyphs sit on the baseline and look high next to text; this centres them on its x height
   config.GlyphOffset.y = merge ? (size * merged_icon_offset_ratio) : 0.0f;

   for (const auto* file_name : icon_font_files)
   {
      const auto path = font_directory / file_name;
      if (std::filesystem::is_regular_file(path))
      {
         return ImGui::GetIO().Fonts->AddFontFromFileTTF(path.string().c_str(), size, &config, glyph_ranges.data());
      }
   }

   return nullptr;
}
}  // namespace

void applyWorkbenchStyle(bool dark)
{
   current_palette = dark ? &dark_palette : &light_palette;
   const auto& palette = *current_palette;

   auto& style = ImGui::GetStyle();

   style.WindowPadding = {16.0f, 14.0f};
   style.FramePadding = {10.0f, 6.0f};
   style.ItemSpacing = {10.0f, 8.0f};
   style.ItemInnerSpacing = {8.0f, 6.0f};
   style.ScrollbarSize = 12.0f;
   style.GrabMinSize = 10.0f;

   style.WindowRounding = 0.0f;
   style.ChildRounding = 8.0f;
   style.FrameRounding = 6.0f;
   style.PopupRounding = 8.0f;
   style.ScrollbarRounding = 6.0f;
   style.GrabRounding = 5.0f;
   style.TabRounding = 6.0f;

   style.WindowBorderSize = 0.0f;
   style.ChildBorderSize = 1.0f;
   style.FrameBorderSize = 0.0f;
   style.SeparatorTextBorderSize = 1.0f;
   style.SeparatorTextPadding = {0.0f, 6.0f};

   auto* colours = style.Colors;
   colours[ImGuiCol_Text] = palette._text;
   colours[ImGuiCol_TextDisabled] = palette._text_dim;
   colours[ImGuiCol_WindowBg] = palette._background;
   colours[ImGuiCol_ChildBg] = palette._panel;
   colours[ImGuiCol_PopupBg] = palette._panel;
   colours[ImGuiCol_Border] = palette._border;
   colours[ImGuiCol_FrameBg] = palette._frame;
   colours[ImGuiCol_FrameBgHovered] = palette._frame_hovered;
   colours[ImGuiCol_FrameBgActive] = palette._frame_active;
   colours[ImGuiCol_TitleBg] = palette._background;
   colours[ImGuiCol_TitleBgActive] = palette._panel;
   colours[ImGuiCol_MenuBarBg] = palette._panel;
   colours[ImGuiCol_ScrollbarBg] = palette._background;
   colours[ImGuiCol_ScrollbarGrab] = palette._frame_active;
   colours[ImGuiCol_ScrollbarGrabHovered] = palette._border;
   colours[ImGuiCol_CheckMark] = palette._accent;
   colours[ImGuiCol_SliderGrab] = palette._accent;
   colours[ImGuiCol_SliderGrabActive] = palette._accent_hovered;
   colours[ImGuiCol_Button] = palette._frame;
   colours[ImGuiCol_ButtonHovered] = palette._frame_hovered;
   colours[ImGuiCol_ButtonActive] = palette._accent_muted;
   colours[ImGuiCol_Header] = palette._accent_muted;
   colours[ImGuiCol_HeaderHovered] = palette._accent_faint;
   colours[ImGuiCol_HeaderActive] = palette._accent_muted;
   colours[ImGuiCol_Separator] = palette._border;
   colours[ImGuiCol_SeparatorHovered] = palette._accent_muted;
   colours[ImGuiCol_SeparatorActive] = palette._accent;
   colours[ImGuiCol_Tab] = palette._frame;
   colours[ImGuiCol_TabHovered] = palette._frame_hovered;
   colours[ImGuiCol_TabSelected] = palette._accent_muted;
   colours[ImGuiCol_TextSelectedBg] = palette._accent_muted;
   colours[ImGuiCol_NavCursor] = palette._accent;
   colours[ImGuiCol_PlotHistogram] = palette._accent;
}

void loadWorkbenchFonts()
{
   const auto font_directory = windowsFontDirectory();

   icon_glyph_ranges = createIconGlyphRanges();
   text_glyph_ranges = createTextGlyphRanges();
   requested_glyph_ranges = createGlyphRanges(requested_code_points);

   WorkbenchFonts fonts;
   fonts._body = addFontIfPresent(font_directory / "segoeui.ttf", body_font_size, text_glyph_ranges.data());
   if (fonts._body == nullptr)
   {
      fonts._body = ImGui::GetIO().Fonts->AddFontDefault();
   }

   // merged right behind the body font, so menu items and lists can show icons inside their text
   addIconFont(font_directory, body_font_size, icon_glyph_ranges, true);
   addRequestedGlyphFallback(font_directory, body_font_size);

   fonts._heading = addFontIfPresent(font_directory / "seguisb.ttf", heading_font_size);
   if (fonts._heading == nullptr)
   {
      fonts._heading = fonts._body;
   }

   fonts._icon = addIconFont(font_directory, body_font_size, icon_glyph_ranges, false);
   fonts._heading_icon = addIconFont(font_directory, heading_font_size, icon_glyph_ranges, false);

   fonts._code = addFontIfPresent(font_directory / "consola.ttf", code_font_size);
   if (fonts._code == nullptr)
   {
      fonts._code = fonts._body;
   }

   ImGui::GetIO().FontDefault = fonts._body;
   loaded_fonts = fonts;
}

void requestGlyphs(std::string_view utf8_text)
{
   for (size_t offset = 0; offset < utf8_text.size();)
   {
      const auto code_point = decodeUtf8CodePoint(utf8_text, offset);
      offset += code_point._length;

      if ((code_point._value <= last_latin_code_point) || (code_point._value > last_drawable_code_point))
      {
         continue;
      }

      const auto is_new = requested_code_points.insert(static_cast<ImWchar>(code_point._value)).second;
      has_unbuilt_glyph_requests = has_unbuilt_glyph_requests || is_new;
   }
}

bool rebuildFontsWithRequestedGlyphs()
{
   if (!has_unbuilt_glyph_requests)
   {
      return false;
   }

   has_unbuilt_glyph_requests = false;
   ImGui::GetIO().Fonts->Clear();
   loadWorkbenchFonts();
   return true;
}

const WorkbenchFonts& workbenchFonts()
{
   return loaded_fonts;
}

std::string iconText(char16_t code_point)
{
   // every icon lives in the basic multilingual plane, which utf-8 encodes in at most three bytes
   constexpr auto two_byte_limit = 0x800u;
   const auto value = static_cast<unsigned int>(code_point);

   if (value < two_byte_limit)
   {
      return {static_cast<char>(0xC0u | (value >> 6)), static_cast<char>(0x80u | (value & 0x3Fu))};
   }

   return {
      static_cast<char>(0xE0u | (value >> 12)),
      static_cast<char>(0x80u | ((value >> 6) & 0x3Fu)),
      static_cast<char>(0x80u | (value & 0x3Fu))
   };
}

unsigned int dimTextColour()
{
   return ImGui::ColorConvertFloat4ToU32(current_palette->_text_dim);
}

bool isDarkStyle()
{
   return current_palette == &dark_palette;
}

ImVec4 successTextColour()
{
   return current_palette->_success;
}

ImVec4 warningTextColour()
{
   return current_palette->_warning;
}

ImVec4 errorTextColour()
{
   return current_palette->_error;
}
