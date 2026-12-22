#include "TextEditing.h"

#include <imgui_internal.h>

namespace reality::editorui
{
namespace
{

int ResizeString(ImGuiInputTextCallbackData* data)
{
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
    {
        std::string& value = *static_cast<std::string*>(data->UserData);
        value.resize(static_cast<std::size_t>(data->BufTextLen));
        data->Buf = value.data();
    }
    return 0;
}

} // namespace

bool InputString(const char* label, const char* hint, std::string& value, ImGuiInputTextFlags flags)
{
    flags |= ImGuiInputTextFlags_CallbackResize;
    if (hint != nullptr)
    {
        return ImGui::InputTextWithHint(label, hint, value.data(), value.capacity() + 1, flags, ResizeString, &value);
    }
    return ImGui::InputText(label, value.data(), value.capacity() + 1, flags, ResizeString, &value);
}

bool InputStringMultiline(const char* label, std::string& value, ImVec2 size)
{
    return ImGui::InputTextMultiline(label, value.data(), value.capacity() + 1, size,
                                     ImGuiInputTextFlags_CallbackResize, ResizeString, &value);
}

void DiscardDeactivatedText(ImGuiID id) noexcept
{
    ImGuiContext& context = *ImGui::GetCurrentContext();
    if (context.InputTextDeactivatedState.ID == id)
    {
        context.InputTextDeactivatedState.ID = 0;
    }
}

} // namespace reality::editorui
