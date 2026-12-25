#pragma once

#include <RealityEditor/NodeGraph/GraphRect.h>

namespace reality::editor
{

class GraphGeometry;
class GraphSelection;
class GraphViewTransform;

// The overview at the bottom right corner of a graph: the nodes and what is seen. Clicking or dragging in it moves the view.
// It is not shown if the canvas is too small.
//
// Ownership: NodeGraphCanvas. Threads: the Game Thread, during a frame of Dear ImGui.
class GraphMinimap
{
public:
    // true while the mouse is of the minimap, and not of the canvas.
    bool Draw(const GraphGeometry& geometry, const GraphSelection& selection, GraphViewTransform& view);

private:
    bool m_isDragging = false;
};

} // namespace reality::editor
