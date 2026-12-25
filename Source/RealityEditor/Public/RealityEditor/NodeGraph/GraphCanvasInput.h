#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::editor
{

// The mouse over the canvas of a graph in one frame. The canvas fills it from Dear ImGui; a test, by hand.
struct GraphCanvasInput
{
    glm::vec2 m_mouse{0.0f}; // Of the screen.
    glm::vec2 m_mouseDelta{0.0f};
    float m_wheel = 0.0f;
    bool m_isHovered = false; // Over the canvas, and not over a field of a node, a menu or the minimap.
    bool m_isLeftPressed = false; // In this frame.
    bool m_isLeftDown = false;
    bool m_isLeftDoubleClicked = false;
    bool m_isRightPressed = false;
    bool m_isMiddlePressed = false;
    bool m_isMiddleDown = false;
    bool m_isAdditive = false; // Ctrl or Shift.
    bool m_isPanKeyDown = false; // Space or Alt: the left button moves the view.
    bool m_isEscapePressed = false;
};

} // namespace reality::editor
