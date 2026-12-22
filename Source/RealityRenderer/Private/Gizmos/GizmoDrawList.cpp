#include "Gizmos/GizmoDrawList.h"

#include <RealityCore/DebugDraw/DebugDrawData.h>
#include <RealityCore/Math/WorldOrigin.h>

namespace reality::renderer
{

void GizmoDrawList::Build(const core::DebugDrawData& data, const core::WorldOrigin& origin)
{
    m_lines.clear();
    m_triangles.clear();
    for (const core::DebugLine& line : data.m_lines)
    {
        const core::DebugStyle& style = line.m_style;
        if (!(style.m_color.a > 0.0f) || !(style.m_thickness > 0.0f))
        {
            continue;
        }
        GizmoLineData& element = m_lines.emplace_back();
        element.start = origin.ToRelative(line.m_start);
        element.end = origin.ToRelative(line.m_end);
        element.thickness = style.m_thickness;
        element.depthMode = static_cast<std::uint32_t>(style.m_depthMode);
        element.color = style.m_color;
    }
    for (const core::DebugTriangle& triangle : data.m_triangles)
    {
        const core::DebugStyle& style = triangle.m_style;
        if (!(style.m_color.a > 0.0f))
        {
            continue;
        }
        GizmoTriangleData& element = m_triangles.emplace_back();
        element.a = origin.ToRelative(triangle.m_a);
        element.b = origin.ToRelative(triangle.m_b);
        element.c = origin.ToRelative(triangle.m_c);
        element.depthMode = static_cast<std::uint32_t>(style.m_depthMode);
        element.color = style.m_color;
    }
}

} // namespace reality::renderer
