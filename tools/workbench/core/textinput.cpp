#include "textinput.h"

#include <algorithm>

namespace
{
constexpr auto text_capacity = 1024u;
}

bool inputText(const char* label, std::string& text, ImGuiInputTextFlags flags)
{
   text.resize(std::max<std::size_t>(text_capacity, text.size() + 1));
   const auto result = ImGui::InputText(label, text.data(), text.size(), flags);
   text.resize(text.find('\0'));
   return result;
}
