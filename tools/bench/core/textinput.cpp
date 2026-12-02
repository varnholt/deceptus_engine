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

namespace
{
/// imgui asks for a bigger buffer while typing; the string is the buffer, so it grows with it
int resizeStringCallback(ImGuiInputTextCallbackData* data)
{
   if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
   {
      auto* text = static_cast<std::string*>(data->UserData);
      text->resize(static_cast<std::size_t>(data->BufTextLen));
      data->Buf = text->data();
   }

   return 0;
}
}  // namespace

bool inputTextMultiline(const char* label, std::string& text, const ImVec2& size, ImGuiInputTextFlags flags)
{
   return ImGui::InputTextMultiline(
      label, text.data(), text.capacity() + 1, size, flags | ImGuiInputTextFlags_CallbackResize, resizeStringCallback, &text
   );
}
