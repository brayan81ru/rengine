#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarSetResult.h>
#include <RealityCore/DebugDraw/DebugDrawQueue.h>
#include <RealityCore/DebugDraw/DebugShapes.h>

#include "AllocationCounter.h"
#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstddef>
#include <limits>

using namespace reality::core;

namespace
{

constexpr double kTolerance = 1e-6;
// Far from the origin, where float has steps of half a meter.
const glm::dvec3 kFar(8'000'000.0, -3'000'000.0, 5'000'000.0);

struct Drawing
{
    DebugDrawQueue queue;
    DebugDrawData data;

    const DebugDrawData& Get()
    {
        data.Clear();
        queue.CopyTo(data);
        return data;
    }
};

bool IsNear(const glm::dvec3& a, const glm::dvec3& b)
{
    return glm::distance(a, b) < kTolerance;
}

} // namespace

TEST_CASE("DebugShapes: a line keeps its style")
{
    Drawing d;
    DebugStyle style;
    style.m_thickness = 5.0f;
    style.m_depthMode = DebugDepthMode::Always;
    DebugShapes::Line(d.queue, kFar, kFar + glm::dvec3(0.001, 0.0, 0.0), style);
    REQUIRE(d.Get().m_lines.size() == 1u);
    CHECK(d.data.m_lines[0].m_start == kFar);
    CHECK(d.data.m_lines[0].m_end.x - kFar.x == doctest::Approx(0.001).epsilon(1e-5));
    CHECK(d.data.m_lines[0].m_style.m_thickness == 5.0f);
    CHECK(d.data.m_lines[0].m_style.m_depthMode == DebugDepthMode::Always);
}

TEST_CASE("DebugShapes: circles and arcs, far from the origin")
{
    Drawing d;
    const glm::dvec3 normal(0.0, 0.0, 3.0); // Not normalized.
    DebugShapes::Circle(d.queue, kFar, normal, 0.5);
    REQUIRE(d.Get().m_lines.size() == 64u);
    for (std::size_t i = 0; i < d.data.m_lines.size(); ++i)
    {
        const DebugLine& line = d.data.m_lines[i];
        CHECK(glm::distance(line.m_start, kFar) == doctest::Approx(0.5).epsilon(1e-6));
        CHECK(line.m_start.z == kFar.z);
        CHECK(IsNear(line.m_end, d.data.m_lines[(i + 1) % 64].m_start));
    }

    // A quarter, counterclockwise seen from the normal, with from out of the plane.
    d.queue.Clear();
    DebugShapes::Arc(d.queue, kFar, normal, {2.0, 0.0, 7.0}, glm::half_pi<double>(), 2.0);
    REQUIRE(d.Get().m_lines.size() == 16u);
    CHECK(IsNear(d.data.m_lines.front().m_start, kFar + glm::dvec3(2.0, 0.0, 0.0)));
    CHECK(IsNear(d.data.m_lines.back().m_end, kFar + glm::dvec3(0.0, 2.0, 0.0)));

    d.queue.Clear();
    DebugShapes::Arc(d.queue, kFar, normal, {1.0, 0.0, 0.0}, -0.01, 1.0); // Part of a side: rounded up.
    REQUIRE(d.Get().m_lines.size() == 1u);
    CHECK(d.data.m_lines[0].m_end.y < kFar.y);

    d.queue.Clear();
    DebugShapes::Arc(d.queue, kFar, normal, {1.0, 0.0, 0.0}, 100.0, 1.0); // At most a turn.
    CHECK(d.Get().m_lines.size() == 64u);

    d.queue.Clear();
    DebugShapes::Sphere(d.queue, kFar, 1.0);
    CHECK(d.Get().m_lines.size() == 3u * 64u);
}

TEST_CASE("DebugShapes: the sides of a circle are a CVar with limits")
{
    CVarRegistry& cvars = CVarRegistry::Get();
    Drawing d;
    const auto sides = [&d, &cvars](const char* value) {
        REQUIRE(cvars.SetFromText("r.DebugDraw.CircleSegments", value, CVarLayer::Runtime) == CVarSetResult::Applied);
        d.queue.Clear();
        DebugShapes::Circle(d.queue, {}, {0.0, 1.0, 0.0}, 1.0);
        return d.Get().m_lines.size();
    };
    CHECK(sides("1") == 8u);
    CHECK(sides("100") == 100u);
    CHECK(sides("100000") == 512u);
    CHECK(sides("64") == 64u);
}

TEST_CASE("DebugShapes: arrows and axes")
{
    Drawing d;
    const glm::dvec3 end = kFar + glm::dvec3(10.0, 0.0, 0.0);
    DebugShapes::Arrow(d.queue, kFar, end, 3.0);
    REQUIRE(d.Get().m_lines.size() == 1u);
    CHECK(IsNear(d.data.m_lines[0].m_end, kFar + glm::dvec3(7.0, 0.0, 0.0)));
    REQUIRE(d.data.m_triangles.size() == 2u * 64u);
    CHECK(d.data.m_triangles[0].m_c == end); // The tip of a side.
    CHECK(glm::distance(d.data.m_triangles[0].m_a, d.data.m_triangles[1].m_c) == doctest::Approx(1.0));

    // A head longer than the arrow takes all of it, without a line.
    d.queue.Clear();
    DebugShapes::Arrow(d.queue, kFar, end, 100.0);
    CHECK(d.Get().m_lines.empty());
    CHECK(IsNear(d.data.m_triangles[1].m_c, kFar));

    d.queue.Clear();
    WorldTransform transform;
    transform.m_position = kFar;
    transform.m_rotation = glm::angleAxis(glm::half_pi<double>(), glm::dvec3(0.0, 0.0, 1.0));
    transform.m_scale = glm::dvec3(50.0);
    DebugStyle style;
    style.m_color = glm::vec4(0.5f, 0.5f, 0.5f, 0.25f);
    DebugShapes::Axes(d.queue, transform, 2.0, style);
    REQUIRE(d.Get().m_lines.size() == 3u);
    CHECK(d.data.m_lines[0].m_style.m_color == glm::vec4(1.0f, 0.0f, 0.0f, 0.25f));
    CHECK(d.data.m_lines[1].m_style.m_color == glm::vec4(0.0f, 1.0f, 0.0f, 0.25f));
    CHECK(d.data.m_lines[2].m_style.m_color == glm::vec4(0.0f, 0.0f, 1.0f, 0.25f));
    CHECK(IsNear(d.data.m_lines[0].m_end, kFar + glm::dvec3(0.0, 1.6, 0.0))); // X turned to Y, without scale.
    CHECK(d.data.m_triangles.size() == 3u * 2u * 64u);
}

TEST_CASE("DebugShapes: boxes")
{
    Drawing d;
    DebugShapes::Box(d.queue, WorldAabb(kFar, kFar + glm::dvec3(1.0, 2.0, 3.0)));
    REQUIRE(d.Get().m_lines.size() == 12u);
    double total = 0.0;
    for (const DebugLine& line : d.data.m_lines)
    {
        total += glm::distance(line.m_start, line.m_end);
    }
    CHECK(total == doctest::Approx(4.0 * (1.0 + 2.0 + 3.0)));

    d.queue.Clear();
    WorldTransform transform;
    transform.m_position = kFar;
    transform.m_rotation = glm::angleAxis(glm::half_pi<double>(), glm::dvec3(0.0, 1.0, 0.0));
    transform.m_scale = glm::dvec3(2.0, 1.0, 1.0);
    DebugShapes::Box(d.queue, transform, Aabb(glm::vec3(0.0f), glm::vec3(1.0f)));
    REQUIRE(d.Get().m_lines.size() == 12u);
    WorldAabb bounds;
    for (const DebugLine& line : d.data.m_lines)
    {
        bounds.Expand(line.m_start);
        bounds.Expand(line.m_end);
    }
    CHECK(IsNear(bounds.GetMin(), kFar + glm::dvec3(0.0, 0.0, -2.0)));
    CHECK(IsNear(bounds.GetMax(), kFar + glm::dvec3(1.0, 1.0, 0.0)));
}

TEST_CASE("DebugShapes: nothing to draw, and directions that are zero")
{
    Drawing d;
    const glm::dvec3 up(0.0, 1.0, 0.0);
    const glm::dvec3 right(1.0, 0.0, 0.0);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const ScopedAssertRecorder asserts;
    DebugShapes::Circle(d.queue, {}, up, 0.0);
    DebugShapes::Circle(d.queue, {}, up, -1.0);
    DebugShapes::Circle(d.queue, {}, glm::dvec3(nan), 1.0);
    DebugShapes::Sphere(d.queue, {}, nan);
    DebugShapes::Arc(d.queue, {}, up, right, 0.0, 1.0);
    DebugShapes::Arc(d.queue, {}, up, right, nan, 1.0);
    DebugShapes::Arrow(d.queue, {}, {}, 1.0);
    DebugShapes::Arrow(d.queue, {}, right, 0.0);
    DebugShapes::Box(d.queue, WorldAabb());
    DebugShapes::Box(d.queue, WorldTransform(), Aabb());
    DebugShapes::Axes(d.queue, WorldTransform(), 0.0);
    CHECK(asserts.GetCount() == 0u);

    DebugShapes::Circle(d.queue, {}, {}, 1.0);
    DebugShapes::Arc(d.queue, {}, up, {}, 1.0, 1.0);
    DebugShapes::Arc(d.queue, {}, up, up * 2.0, 1.0, 1.0); // Parallel to the normal.
    CHECK(asserts.GetCount() == (REALITY_SHIPPING ? 0u : 3u));
    CHECK(d.Get().m_lines.empty());
    CHECK(d.data.m_triangles.empty());
}

TEST_CASE("DebugShapes: after the first time they allocate nothing")
{
    Drawing d;
    const auto draw = [&d] {
        d.queue.Advance(1.0f);
        DebugShapes::Sphere(d.queue, kFar, 1.0);
        DebugShapes::Axes(d.queue, WorldTransform(), 1.0);
        d.Get();
    };
    draw();
    draw();
    const std::size_t allocations = AllocationCounter::GetCount();
    draw();
    CHECK(AllocationCounter::GetCount() == allocations);
}
