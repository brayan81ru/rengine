#include "EditTracker.h"

#include <imgui_internal.h>

namespace reality::editorui
{
namespace
{

constexpr int kNever = -16; // Before any frame.

} // namespace

EditTracker::EditTracker(ImGuiID fieldId)
    : m_key(ImHashStr("##edit", 0, fieldId))
{
    const int lastFrame = ImGui::GetStateStorage()->GetInt(m_key, kNever);
    m_wasEditing = lastFrame >= ImGui::GetFrameCount() - 1;
}

EditResult EditTracker::Finish(bool isEditing, bool isChanged, std::uint8_t components, bool canCancel)
{
    EditResult result;
    result.started = !m_wasEditing && (isEditing || isChanged);
    const bool isOver = (m_wasEditing || result.started) && !isEditing;
    result.cancelled = isOver && canCancel && ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    result.finished = isOver && !result.cancelled;
    result.changed = isChanged && !result.cancelled;
    result.changedComponents = result.changed ? components : std::uint8_t{0};

    // Idle fields write nothing, so the storage only grows with the fields that the user touches.
    if (isEditing)
    {
        ImGui::GetStateStorage()->SetInt(m_key, ImGui::GetFrameCount());
    }
    else if (m_wasEditing)
    {
        ImGui::GetStateStorage()->SetInt(m_key, kNever);
    }
    return result;
}

void EditTracker::Merge(EditResult& total, const EditResult& component) noexcept
{
    total.started |= component.started;
    total.changed |= component.changed;
    total.finished |= component.finished;
    total.cancelled |= component.cancelled;
    total.changedComponents |= component.changedComponents;
}

} // namespace reality::editorui
