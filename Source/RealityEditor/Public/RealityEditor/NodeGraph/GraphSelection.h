#pragma once

#include <RealityCore/NodeGraph/GraphConnection.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace reality::core
{
struct AnnotatedGraph;
}

namespace reality::editor
{

// What is selected in the canvas of a graph: nodes, or one connection, or one group, or one comment. It is not part of the
// undo. A value type.
class GraphSelection
{
public:
    // In the order in which they were selected. The last one is the active one, whose values the details show.
    std::span<const core::NodeId> GetNodes() const noexcept { return m_nodes; }
    core::NodeId GetActive() const noexcept { return m_nodes.empty() ? core::NodeId{} : m_nodes.back(); }
    const std::optional<core::GraphConnection>& GetConnection() const noexcept { return m_connection; }
    std::uint32_t GetGroup() const noexcept { return m_group; } // Zero: none.
    std::uint32_t GetComment() const noexcept { return m_comment; } // Zero: none.

    bool Contains(core::NodeId node) const noexcept;
    bool IsEmpty() const noexcept;

    // Each of these forgets the other kinds.
    void SetNodes(std::vector<core::NodeId> nodes); // Without repetitions (asserted).
    void Toggle(core::NodeId node);
    void SetConnection(const core::GraphConnection& connection);
    void SetGroup(std::uint32_t group);
    void SetComment(std::uint32_t comment);
    void Clear() noexcept;

    void Prune(const core::AnnotatedGraph& graph); // Forgets what no longer exists. Once per frame: undo may have removed it.

private:
    std::vector<core::NodeId> m_nodes;
    std::optional<core::GraphConnection> m_connection;
    std::uint32_t m_group = 0;
    std::uint32_t m_comment = 0;
};

} // namespace reality::editor
