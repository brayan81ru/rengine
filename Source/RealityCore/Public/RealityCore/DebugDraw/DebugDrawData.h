#pragma once

#include <RealityCore/DebugDraw/DebugLine.h>
#include <RealityCore/DebugDraw/DebugTriangle.h>

#include <vector>

namespace reality::core
{

// The debug primitives of a frame, from DebugDrawQueue to the renderer. The triangles are drawn first and then the
// lines, each list in its order: the last one goes on top, because they do not hide each other.
//
// A value type: copies are independent across threads.
struct DebugDrawData
{
    std::vector<DebugLine> m_lines;
    std::vector<DebugTriangle> m_triangles;

    // Keeps the memory of the vectors.
    void Clear() noexcept
    {
        m_lines.clear();
        m_triangles.clear();
    }
};

} // namespace reality::core
