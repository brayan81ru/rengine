#pragma once

#include <RealityEditor/Picking/ScenePicker.h>
#include <RealityEditor/Viewport/IViewportTool.h>

#include <imgui.h>

namespace reality::editor
{

class SceneEditState;
class SceneIconTool;

// Selects in the viewport: a click, the nearest mesh; a drag, everything whose box, projected, touches the rectangle. Ctrl
// or Shift take out or add; a click on nothing without them leaves nothing selected. It goes after every other tool.
//
// A drag starts beyond the io.MouseDragThreshold of Dear ImGui. Escape cancels it.
//
// Ownership: the application. Everything given must outlive it. Threads: the Game Thread.
class SelectionTool final : public IViewportTool
{
public:
    // icons: may be null.
    SelectionTool(SceneEditState& state, PickMeshes* meshes, const SceneIconTool* icons) noexcept;

    bool Update(const ViewportToolFrame& frame) override;

private:
    void SelectRectangle(const ViewportToolFrame& frame, const ImVec2& end);

    SceneEditState& m_state;
    const SceneIconTool* m_icons;
    ScenePicker m_picker;
    ImVec2 m_start;
    bool m_isPressed = false;
    bool m_isDragging = false;
    bool m_isAdditive = false; // Of the click that is waiting for the picker.
};

} // namespace reality::editor
