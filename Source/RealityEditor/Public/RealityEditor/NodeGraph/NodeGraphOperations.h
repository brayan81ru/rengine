#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/GraphConnection.h>
#include <RealityCore/NodeGraph/GraphEditResult.h>
#include <RealityCore/NodeGraph/NodeId.h>
#include <RealityEditor/NodeGraph/GraphFragment.h>
#include <RealityEditor/NodeGraph/GraphPinRef.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reality::core
{
struct NodeType;
}

namespace reality::editor
{

class INodeGraphDocument;

// What the user can do to a graph. Each function is one step of undo; one that can do nothing leaves none. The canvas, its
// menus and the tests call the same ones.
//
// Stateless. Threads: the Game Thread.
class NodeGraphOperations
{
public:
    NodeGraphOperations() = delete;

    // wire: an existing pin, which is connected to the first input or output of the new node that takes it. No node if the type
    // is unique and there is one.
    static core::NodeId AddNode(INodeGraphDocument& document, const core::NodeType& type, const glm::vec2& position,
                                const std::optional<GraphPinRef>& wire = std::nullopt);

    // The unique nodes stay. Returns how many were removed.
    static std::size_t RemoveNodes(INodeGraphDocument& document, std::span<const core::NodeId> nodes);

    // a and b, in any order: an output and an input. An input that already has a connection and only takes one changes it.
    // replaced: a connection that goes away in the same step, such as the wire that was taken from its input.
    // A node without other connections takes the variant of its family whose input has the type of what arrives, so a
    // "Multiply" added from the menu becomes one of colors when a color is connected to it. It then has another id.
    static core::GraphEditResult Connect(INodeGraphDocument& document, const GraphPinRef& a, const GraphPinRef& b,
                                         const std::optional<core::GraphConnection>& replaced = std::nullopt);

    // What Connect would return, without changing anything, and the same as a sentence for the user: "Float3 does not
    // convert to Texture". Empty: it can be connected.
    static core::GraphEditResult CanConnect(const INodeGraphDocument& document, const GraphPinRef& a, const GraphPinRef& b);
    static std::string ExplainConnect(const INodeGraphDocument& document, const GraphPinRef& a, const GraphPinRef& b);

    static bool Disconnect(INodeGraphDocument& document, const GraphPinRef& pin); // Everything of the pin.

    // Everything of every pin of the nodes. Returns how many connections were removed.
    static std::size_t DisconnectNodes(INodeGraphDocument& document, std::span<const core::NodeId> nodes);

    // Another type of the same core::NodeMetadata::kFamily: "Add" from Float to Float3. The node keeps its place, and the
    // connections and constants whose pin has the same name and still fits. It is a node with another id, which is returned.
    static core::NodeId ChangeVariant(INodeGraphDocument& document, core::NodeId node, const core::NodeType& type);

    // Without the unique nodes.
    static GraphFragment Copy(const INodeGraphDocument& document, std::span<const core::NodeId> nodes);

    // Returns the new nodes, to select them. Empty if the fragment is of another schema.
    static std::vector<core::NodeId> Paste(INodeGraphDocument& document, const GraphFragment& fragment,
                                           const glm::vec2& position);

    static std::uint32_t Group(INodeGraphDocument& document, std::string name, std::span<const core::NodeId> nodes);
    static bool Ungroup(INodeGraphDocument& document, std::uint32_t group); // The nodes stay.
    static std::uint32_t AddComment(INodeGraphDocument& document, const glm::vec2& position);
    static bool RemoveComment(INodeGraphDocument& document, std::uint32_t comment);
    static bool SetGroupName(INodeGraphDocument& document, std::uint32_t group, std::string name);
    static bool SetCommentText(INodeGraphDocument& document, std::uint32_t comment, std::string text);

    // GraphAutoLayout as one step. false: the nodes already were there.
    static bool Arrange(INodeGraphDocument& document);
};

} // namespace reality::editor
