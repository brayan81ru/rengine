#pragma once

#include <RealityCore/NodeGraph/NodeId.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <vector>

namespace reality::core
{
struct AnnotatedGraph;
}

namespace reality::editor
{

// The values of the nodes of a graph for the common inspector, and for the fields that the canvas draws on a node: both
// have the same limits, reset and undo. The object is the id of the node, so several nodes of one type are edited at once.
//
// PropertyAddress:
//   m_component   The name of the node type: Describe and ReadDefault need no object.
//   m_path        "Property.<name>", or "Input.<name>" for the constant of an input, which is read only while it is
//                 connected.
// Labels, help and limits: core::PropertyMetadata in NodePropertyDesc::m_metadata and PinDesc::m_metadata.
//
// As in every source, Write leaves no undo: PropertyEditSession does.
//
// Ownership: whoever has the graph, which outlives it at the same address. Threads: the Game Thread.
class NodePropertySource final : public IPropertySource
{
public:
    // types: with those of GraphValue, and of the objects that the nodes have, such as curves. Frozen. It must outlive it.
    NodePropertySource(const core::TypeRegistry& types, core::AnnotatedGraph& graph) noexcept
        : m_types(types)
        , m_graph(graph)
    {
    }

    // In the order of the node type. Of the inputs, those that have a constant. Empty if the node does not exist.
    std::vector<PropertyAddress> GetProperties(core::NodeId node) const;
    std::vector<PropertyAddress> GetInputs(core::NodeId node) const;

    const core::TypeRegistry& GetTypes() const noexcept override { return m_types; }
    PropertyDescription Describe(const PropertyAddress& address) const override;
    PropertyValue Read(PropertyObject object, const PropertyAddress& address) const override;
    PropertyValue ReadDefault(const PropertyAddress& address) const override;
    PropertyWriteResult Write(PropertyObject object, const PropertyAddress& address, const PropertyValue& value,
                              std::uint8_t components = kAllComponents) override;
    bool IsReadOnly(PropertyObject object, const PropertyAddress& address) const override;

private:
    const core::TypeRegistry& m_types;
    core::AnnotatedGraph& m_graph;
};

} // namespace reality::editor
