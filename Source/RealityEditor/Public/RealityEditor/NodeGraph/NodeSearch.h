#pragma once

#include <RealityCore/NodeGraph/NodeId.h>
#include <RealityEditor/NodeGraph/GraphPinRef.h>

#include <optional>
#include <string_view>
#include <vector>

namespace reality::core
{
struct NodeType;
}

namespace reality::editor
{

class INodeGraphDocument;

// Which nodes the menu of adding offers.
//
// Stateless. Threads: the Game Thread.
class NodeSearch
{
public:
    NodeSearch() = delete;

    // text: words that must be in the name, the category, the tooltip or the keywords, in any order and case. Empty: all.
    // wire: only the types with a pin that takes it.
    //
    // One type of each core::NodeMetadata::kFamily: the one whose pin has the same type as the wire or, without a wire, the
    // first one registered. By category and then in registration order; with a text, the names that start with it first.
    // Without the unique types.
    static std::vector<const core::NodeType*> Find(const INodeGraphDocument& document, std::string_view text,
                                                   const std::optional<GraphPinRef>& wire = std::nullopt);

    // The other variants of the family of a node, in registration order. Empty if it has none.
    static std::vector<const core::NodeType*> FindVariants(const INodeGraphDocument& document, core::NodeId node);
};

} // namespace reality::editor
