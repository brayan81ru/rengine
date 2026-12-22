#pragma once

#include <compare>
#include <cstdint>

namespace reality::core
{

// Identity of a node inside its graph. Stored in files and never reused in the same graph, so tools can keep it:
// a selection, or the map from generated lines to nodes.
struct NodeId
{
    std::uint32_t m_value = 0; // Zero: no node.

    explicit constexpr operator bool() const noexcept { return m_value != 0; }

    friend constexpr auto operator<=>(const NodeId&, const NodeId&) noexcept = default;
};

} // namespace reality::core
