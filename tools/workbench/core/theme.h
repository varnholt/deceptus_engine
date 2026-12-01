#pragma once

#include <string>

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
