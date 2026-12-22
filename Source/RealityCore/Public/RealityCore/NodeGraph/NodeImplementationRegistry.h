#pragma once

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/NodeGraph/NodeType.h>

#include <memory>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reality::core
{

// What each node type does in one backend: an INodeEvaluator to run it, an INodeEmitter to generate code. A schema
// may have several, in different modules, and none knows the others.
//
// Ownership: owns the implementations. The schema must be frozen and outlive it.
// Threads: one thread while it is filled; then every const function is safe from any thread.
template <class Interface>
class NodeImplementationRegistry
{
public:
    explicit NodeImplementationRegistry(const NodeGraphSchema& schema) noexcept
        : m_schema(&schema)
    {
    }

    // Asserts and returns false if the node type does not exist or already has one.
    bool Add(std::string_view nodeType, std::unique_ptr<Interface> implementation)
    {
        const NodeType* const type = m_schema->FindNodeType(nodeType);
        const bool isValid = type != nullptr && implementation != nullptr && !m_implementations.contains(type);
        REALITY_ASSERT_MSG(isValid, "Unknown node type, or it already has an implementation");
        if (isValid)
        {
            m_implementations.emplace(type, std::move(implementation));
        }
        return isValid;
    }

    // nullptr if it has none.
    const Interface* Find(const NodeType& type) const noexcept
    {
        const auto found = m_implementations.find(&type);
        return found != m_implementations.end() ? found->second.get() : nullptr;
    }

    // Node types without an implementation, in registration order. For a test of each backend.
    std::vector<const NodeType*> GetMissing() const
    {
        std::vector<const NodeType*> missing;
        for (const NodeType* const type : m_schema->GetNodeTypes())
        {
            if (!m_implementations.contains(type))
            {
                missing.push_back(type);
            }
        }
        return missing;
    }

private:
    const NodeGraphSchema* m_schema;
    // Never iterated: the order of its elements depends on addresses.
    std::unordered_map<const NodeType*, std::unique_ptr<Interface>> m_implementations;
};

} // namespace reality::core
