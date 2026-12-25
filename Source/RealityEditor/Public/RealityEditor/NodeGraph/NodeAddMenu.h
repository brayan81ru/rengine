#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEditor/NodeGraph/GraphPinRef.h>

#include <cstddef>
#include <optional>
#include <string>

namespace reality::core
{
struct NodeType;
}

namespace reality::editor
{

class INodeGraphDocument;

// The popup that adds a node: a search that takes the keyboard, the arrows and Enter, and, without text, the categories as
// submenus. What it offers is of NodeSearch.
//
// Ownership: NodeGraphCanvas. Threads: the Game Thread, during a frame of Dear ImGui.
class NodeAddMenu
{
public:
    // position: of the canvas, where the node will be. wire: only what fits it.
    void Open(const glm::vec2& position, const std::optional<GraphPinRef>& wire = std::nullopt);

    // Every frame, in the window of the canvas. The one that was chosen in this frame; usually null.
    const core::NodeType* Draw(const INodeGraphDocument& document);

    const glm::vec2& GetPosition() const noexcept { return m_position; }
    const std::optional<GraphPinRef>& GetWire() const noexcept { return m_wire; }

private:
    glm::vec2 m_position{0.0f};
    std::optional<GraphPinRef> m_wire;
    std::string m_text;
    std::size_t m_highlighted = 0;
    bool m_isOpenWanted = false;
};

} // namespace reality::editor
