#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <RealityEditor/NodeGraph/GraphNodeNote.h>

#include <span>

namespace reality::editor
{

class GraphGeometry;
class GraphSelection;
class GraphViewTransform;
class INodeGraphDocument;
class NodeGraphInteraction;

// Draws a graph in the current window of Dear ImGui, with the numbers of GraphGeometry and the look of the node editor of
// the previous editor of the author (C) Brayan Rivas. Nodes out of the view are not drawn, and under a zoom of 0.72 they
// have no small text.
//
// Stateless. Threads: the Game Thread, during a frame of Dear ImGui.
class NodeGraphPainter
{
public:
    NodeGraphPainter() = delete;

    static void Draw(const INodeGraphDocument& document, const GraphGeometry& geometry, const GraphViewTransform& view,
                     const GraphSelection& selection, const NodeGraphInteraction& interaction,
                     std::span<const GraphNodeNote> notes, const glm::vec2& mouse, bool isHovered,
                     core::NodeId fieldsNode = {}); // Its values are not written: the canvas puts fields there.
};

} // namespace reality::editor
