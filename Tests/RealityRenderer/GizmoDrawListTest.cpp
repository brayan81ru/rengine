#include "Gizmos/GizmoDrawList.h"

#include "../RealityCore/AllocationCounter.h"

#include <RealityCore/DebugDraw/DebugDrawData.h>
#include <RealityCore/Math/WorldOrigin.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <limits>

using namespace reality::core;
using namespace reality::renderer;

TEST_CASE("GizmoDrawList: relative to the camera without losing precision, and in order")
{
    const glm::dvec3 camera(1.0e7, -2.0e7, 3.0e7);
    DebugDrawData data;
    for (int i = 0; i < 3; ++i)
    {
        DebugLine& line = data.m_lines.emplace_back();
        line.m_start = camera + glm::dvec3(0.125, 0.25, -0.5 - i);
        line.m_end = camera + glm::dvec3(1.0, 2.0, -3.0);
        line.m_style = {glm::vec4(0.1f, 0.2f, 0.3f, 0.4f), 1.5f, static_cast<DebugDepthMode>(i), 7.0f};
        DebugTriangle& triangle = data.m_triangles.emplace_back();
        triangle.m_a = camera + glm::dvec3(0.5, 0.0, -1.0 - i);
        triangle.m_b = camera + glm::dvec3(0.0, 0.5, -1.0);
        triangle.m_c = camera + glm::dvec3(0.0, 0.0, -1.5);
        triangle.m_style = line.m_style;
        triangle.m_style.m_thickness = 0.0f; // Ignored.
    }

    GizmoDrawList list;
    list.Build(data, WorldOrigin(camera));
    REQUIRE(list.GetLines().size() == 3);
    REQUIRE(list.GetTriangles().size() == 3);
    for (int i = 0; i < 3; ++i)
    {
        const GizmoLineData& line = list.GetLines()[static_cast<std::size_t>(i)];
        CHECK(line.start == glm::vec3(0.125f, 0.25f, -0.5f - static_cast<float>(i)));
        CHECK(line.end == glm::vec3(1.0f, 2.0f, -3.0f));
        CHECK(line.thickness == 1.5f);
        CHECK(line.depthMode == static_cast<std::uint32_t>(i));
        CHECK(line.color == glm::vec4(0.1f, 0.2f, 0.3f, 0.4f));
        const GizmoTriangleData& triangle = list.GetTriangles()[static_cast<std::size_t>(i)];
        CHECK(triangle.a == glm::vec3(0.5f, 0.0f, -1.0f - static_cast<float>(i)));
        CHECK(triangle.b == glm::vec3(0.0f, 0.5f, -1.0f));
        CHECK(triangle.c == glm::vec3(0.0f, 0.0f, -1.5f));
        CHECK(triangle.depthMode == static_cast<std::uint32_t>(i));
        CHECK(triangle.color == glm::vec4(0.1f, 0.2f, 0.3f, 0.4f));
    }

    list.Build({}, WorldOrigin(camera));
    CHECK(list.GetLines().empty());
    CHECK(list.GetTriangles().empty());
}

TEST_CASE("GizmoDrawList: what cannot be seen is left out")
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    DebugDrawData data;
    for (const float opacity : {0.0f, -1.0f, nan, 0.5f})
    {
        for (const float thickness : {0.0f, -1.0f, nan, 0.5f})
        {
            data.m_lines.emplace_back().m_style = {glm::vec4(1.0f, 1.0f, 1.0f, opacity), thickness};
        }
        data.m_triangles.emplace_back().m_style.m_color.a = opacity;
    }
    GizmoDrawList list;
    list.Build(data, WorldOrigin(glm::dvec3(0.0)));
    CHECK(list.GetLines().size() == 1);
    CHECK(list.GetTriangles().size() == 1);
}

TEST_CASE("GizmoDrawList: building again allocates nothing")
{
    DebugDrawData data;
    data.m_lines.resize(5000);
    data.m_triangles.resize(3000);
    GizmoDrawList list;
    list.Build(data, WorldOrigin(glm::dvec3(0.0)));
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 20; ++frame)
    {
        list.Build(data, WorldOrigin(glm::dvec3(static_cast<double>(frame))));
    }
    CHECK(AllocationCounter::GetCount() == before);
    CHECK(list.GetLines().size() == 5000);
    CHECK(list.GetTriangles().size() == 3000);
}
