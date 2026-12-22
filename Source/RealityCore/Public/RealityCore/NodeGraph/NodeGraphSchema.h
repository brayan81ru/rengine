#pragma once

#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/NodeGraph/PinConversion.h>
#include <RealityCore/NodeGraph/PinType.h>
#include <RealityCore/NodeGraph/PinTypeId.h>

#include <memory>
#include <string_view>
#include <vector>

namespace reality::core
{

// The pin types, conversions and node types of one family of graphs: one schema for materials, another one for
// scripts. Two phases, as TypeRegistry: registration, and read-only use after Freeze.
//
// The Add functions assert and return false, without registering anything, if the schema is frozen or the
// description breaks a rule stated in its struct: a repeated or empty name, an unknown pin type, a default value of
// the wrong type, a version 0.
//
// Ownership: owns the descriptions. Whoever defines the family owns the schema; there is no global instance.
// Lifetime: must outlive every graph, registry and program that uses it.
// Threads: one thread until Freeze; then every const function is safe from any thread, without locks.
class NodeGraphSchema
{
public:
    NodeGraphSchema();
    ~NodeGraphSchema();

    NodeGraphSchema(const NodeGraphSchema&) = delete;
    NodeGraphSchema& operator=(const NodeGraphSchema&) = delete;

    bool AddPinType(PinType type);

    // Both pin types must be registered, be different and be PinKind::Value.
    bool AddConversion(const PinConversion& conversion);

    // The types of its pins must be registered.
    bool AddNodeType(NodeType type);

    void Freeze() noexcept;
    bool IsFrozen() const noexcept;

    // nullptr if not registered.
    const PinType* FindPinType(PinTypeId id) const noexcept;
    const PinConversion* FindConversion(PinTypeId from, PinTypeId to) const noexcept;
    const NodeType* FindNodeType(std::string_view name) const noexcept;

    // Whether an output of type from can feed an input of type to: the same type, or a registered conversion.
    bool IsCompatible(PinTypeId from, PinTypeId to) const noexcept;

    // In registration order.
    std::vector<const NodeType*> GetNodeTypes() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::core
