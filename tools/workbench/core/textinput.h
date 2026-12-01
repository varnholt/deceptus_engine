#pragma once

#include <string>

#include "imgui.h"

/// \brief an imgui text field that edits a std::string
///
/// imgui edits a fixed char buffer; this gives the string room for a path while editing and
/// trims it back afterwards
/// \return what ImGui::InputText returns: true when edited, or with
///         ImGuiInputTextFlags_EnterReturnsTrue when enter was pressed
bool inputText(const char* label, std::string& text, ImGuiInputTextFlags flags = ImGuiInputTextFlags_None);
