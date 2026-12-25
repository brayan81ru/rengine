#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEditor/NodeGraph/GraphRect.h>

namespace reality::editor
{

// What part of a graph is seen: from the units of the canvas to pixels of the screen and back. A value type.
//
// CVars sys.Editor.Graph.MinZoom and sys.Editor.Graph.MaxZoom: 0.1 and 2.2 by default, as in the previous editor.
class GraphViewTransform
{
public:
    void SetArea(const GraphRect& screen) noexcept { m_area = screen; } // Where the canvas is drawn. Once per frame.
    const GraphRect& GetArea() const noexcept { return m_area; }

    float GetZoom() const noexcept { return m_zoom; } // Pixels for each unit.

    glm::vec2 ToScreen(const glm::vec2& canvas) const noexcept;
    glm::vec2 ToCanvas(const glm::vec2& screen) const noexcept;
    GraphRect GetVisible() const noexcept; // In the units of the canvas.

    void Pan(const glm::vec2& pixels) noexcept;

    // steps: of the wheel. The point of the canvas under the cursor does not move.
    void ZoomAt(const glm::vec2& screen, float steps) noexcept;

    // All of the rectangle, centered, with a margin. Never larger than maxZoom.
    // coveredWidth: of the left of the area, in screen units, that is left free.
    void Frame(const GraphRect& canvas, float maxZoom = 1.0f, float coveredWidth = 0.0f) noexcept;

    void CenterOn(const glm::vec2& canvas) noexcept; // For the minimap.

private:
    GraphRect m_area{};
    glm::vec2 m_origin{0.0f}; // The point of the canvas at the top left corner of the area.
    float m_zoom = 1.0f;
};

} // namespace reality::editor
