#pragma once

#include <RealityCore/NodeGraph/NodeId.h>

namespace reality::assetmeta
{
struct CompiledMaterialGraph;
}

namespace reality::editor
{

// The HLSL that a graph generates, to read and copy, never to edit. The lines of the active node are marked.
//
// Stateless. Threads: the Game Thread, during a frame of Dear ImGui.
class MaterialGraphCodeView
{
public:
    MaterialGraphCodeView() = delete;

    // In what the current window leaves. Returns the node of the line that was clicked in this frame; usually none.
    static core::NodeId Draw(const assetmeta::CompiledMaterialGraph& graph, core::NodeId active);
};

} // namespace reality::editor
