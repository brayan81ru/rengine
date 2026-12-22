#include <RealityEditorUI/Widgets/ContextMenu.h>

#include <imgui.h>

namespace reality::editorui
{

ContextMenu::ContextMenu(const char* id, ContextMenuTarget target)
    : m_isOpen(target == ContextMenuTarget::LastItem
                   ? ImGui::BeginPopupContextItem(id, ImGuiPopupFlags_MouseButtonRight)
                   : ImGui::BeginPopupContextWindow(
                         id, ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
{
}

ContextMenu::~ContextMenu()
{
    if (m_isOpen)
    {
        ImGui::EndPopup();
    }
}

} // namespace reality::editorui
