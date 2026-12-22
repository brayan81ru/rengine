#pragma once

#include <RealityEditorUI/Widgets/EditResult.h>

#include <imgui.h>

#include <cstdint>

namespace reality::editorui
{

// Turns "the field has the focus in this frame" into the events of EditResult. It remembers the last frame in which each
// field was being edited, in the storage of the window: one that stops being drawn forgets its edit on its own.
// Create it before submitting the field, with the id stack of the field, and call Finish once, after it.
class EditTracker
{
public:
    explicit EditTracker(ImGuiID fieldId);

    bool WasEditing() const noexcept { return m_wasEditing; }

    // isChanged: the parameter has a new value. components: its mask, only reported with isChanged.
    // canCancel: whether Escape in the frame in which the edit ends cancels it.
    EditResult Finish(bool isEditing, bool isChanged, std::uint8_t components = 1, bool canCancel = true);

    // Adds the events of one component to those of a field of several.
    static void Merge(EditResult& total, const EditResult& component) noexcept;

private:
    ImGuiID m_key;
    bool m_wasEditing;
};

} // namespace reality::editorui
