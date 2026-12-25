#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::editor
{

// A rectangle of the canvas of a graph, in the units of core::GraphNode::m_position, or of the screen where it says so.
struct GraphRect
{
    glm::vec2 m_min{0.0f};
    glm::vec2 m_max{0.0f}; // Not less than m_min.

    // With the edges.
    bool Contains(const glm::vec2& point) const noexcept
    {
        return point.x >= m_min.x && point.y >= m_min.y && point.x <= m_max.x && point.y <= m_max.y;
    }

    bool Intersects(const GraphRect& other) const noexcept
    {
        return other.m_max.x >= m_min.x && other.m_max.y >= m_min.y && other.m_min.x <= m_max.x && other.m_min.y <= m_max.y;
    }

    glm::vec2 GetSize() const noexcept { return m_max - m_min; }
    glm::vec2 GetCenter() const noexcept { return (m_min + m_max) * 0.5f; }

    friend bool operator==(const GraphRect&, const GraphRect&) = default;
};

} // namespace reality::editor
