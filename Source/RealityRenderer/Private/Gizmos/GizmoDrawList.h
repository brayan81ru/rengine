#pragma once

#include "ShaderTypes/GizmoLineData.h"
#include "ShaderTypes/GizmoTriangleData.h"

#include <span>
#include <vector>

namespace reality::core
{
struct DebugDrawData;
class WorldOrigin;
}

namespace reality::renderer
{

// The debug primitives of a frame as the GPU reads them, relative to the camera. Only the CPU.
//
// Ownership: SceneRenderer, which reuses it: after the first frames it allocates nothing.
// Threads: the Render Thread.
class GizmoDrawList
{
public:
    // Replaces everything. Each list keeps its order. Leaves out what cannot be seen: without opacity, and lines
    // without thickness.
    void Build(const core::DebugDrawData& data, const core::WorldOrigin& origin);

    // Valid until the next Build.
    std::span<const GizmoLineData> GetLines() const noexcept { return m_lines; }
    std::span<const GizmoTriangleData> GetTriangles() const noexcept { return m_triangles; }

private:
    std::vector<GizmoLineData> m_lines;
    std::vector<GizmoTriangleData> m_triangles;
};

} // namespace reality::renderer
