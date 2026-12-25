#pragma once

#include <RealityCore/NodeGraph/NodePropertyDesc.h>
#include <RealityCore/NodeGraph/PinDesc.h>
#include <RealityCore/Reflection/Metadata.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{

struct NodeGraphData;

// Description of a kind of node, without behavior: each backend provides that with a NodeImplementationRegistry.
//
// The pins are fixed. An operation over several types is one node type for each, "Add.Float" and "Add.Vec3", and one
// with a variable number of pins is one node type for each count, or a single pin of Multiple capacity.
//
// Ownership: owned by its NodeGraphSchema, at a stable address. Immutable once registered.
struct NodeType
{
    std::string m_name; // Unique in the schema. Stored in files.
    std::vector<PinDesc> m_inputs;
    std::vector<PinDesc> m_outputs;
    std::vector<NodePropertyDesc> m_properties;

    // Increase it when a pin or property is renamed, removed or changes its meaning. Starts at 1.
    // Adding a pin or property does not require it: old graphs get the default.
    std::uint32_t m_version = 1;

    // Converts a stored node written with an older version, before it is checked. It may change that node and the
    // connections that name its pins, but not add nor remove nodes. The data is untrusted. Null if not needed.
    void (*m_upgrade)(NodeGraphData& graph, std::size_t nodeIndex, std::uint32_t storedVersion) = nullptr;

    Metadata m_metadata; // For tools, with the keys of NodeMetadata.

    // Whether some pin is PinKind::Flow. Such a node runs when control reaches it; any other one, a value node, runs
    // when its outputs are needed. Computed by NodeGraphSchema::AddNodeType.
    bool m_isFlowNode = false;

    // Empty result if there is none with that name.
    std::optional<std::uint32_t> FindInput(std::string_view name) const noexcept;
    std::optional<std::uint32_t> FindOutput(std::string_view name) const noexcept;
    std::optional<std::uint32_t> FindProperty(std::string_view name) const noexcept;
};

} // namespace reality::core
