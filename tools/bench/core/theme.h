#pragma once

#include <string>
#include <string_view>

#include "imgui.h"

/// \brief the fonts the workbench draws with; any of them may be imgui's built-in font
struct WorkbenchFonts
{
   ImFont* _body = nullptr;          //!< everything that is not a heading
   ImFont* _heading = nullptr;       //!< the plugin title above each page
   ImFont* _icon = nullptr;          //!< icons beside body text; null without the icon font
   ImFont* _heading_icon = nullptr;  //!< icons at heading size; null without the icon font
   ImFont* _code = nullptr;          //!< monospace text for scripts; the body font without consolas
};

/// \brief sets the workbench's colours, spacing and rounding on the current imgui context
/// \param dark picks the dark palette, otherwise the light one; can be called again to switch
void applyWorkbenchStyle(bool dark);

//! whether the last applyWorkbenchStyle() picked the dark palette
[[nodiscard]] bool isDarkStyle();

/// \brief adds the workbench fonts to the current imgui context's atlas
///
/// segoe ui and segoe fluent icons are taken from the windows font directory so the executable
/// stays a single file; where they are missing, imgui's built-in font is used and icons are left
/// out. every icon listed in icons.h is baked.
void loadWorkbenchFonts();

/// \brief asks for every character of a text to be drawable, such as the strings of a locale file
///
/// the atlas holds only latin characters up front, so it stays small. requested characters are
/// added from segoe ui where it has them, and otherwise from a japanese windows font (yu gothic,
/// meiryo or ms gothic) merged into the body font; without one they stay unknown glyphs. they
/// take effect when rebuildFontsWithRequestedGlyphs() runs between two frames.
/// \param utf8_text any text; characters already in the atlas cost nothing
void requestGlyphs(std::string_view utf8_text);

/// \brief rebuilds the font atlas if requestGlyphs() asked for characters it does not hold yet
///
/// must not run inside a frame. the fonts in workbenchFonts() are replaced by the rebuild.
/// \return true when the atlas was rebuilt and its texture has to be uploaded again
[[nodiscard]] bool rebuildFontsWithRequestedGlyphs();

/// \brief the fonts loadWorkbenchFonts() added, for the widgets that draw icons
[[nodiscard]] const WorkbenchFonts& workbenchFonts();

/// \brief an icon code point as utf-8, the encoding imgui draws text in
[[nodiscard]] std::string iconText(char16_t code_point);

//! colour for secondary text such as descriptions and hints
[[nodiscard]] unsigned int dimTextColour();

//! text colours for results and markers, readable on the current palette's background
[[nodiscard]] ImVec4 successTextColour();
[[nodiscard]] ImVec4 warningTextColour();
[[nodiscard]] ImVec4 errorTextColour();
