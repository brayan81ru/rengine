#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarSetResult.h>
#include <RealityCore/DebugDraw/DebugDrawQueue.h>

#include "AllocationCounter.h"
#include "MemoryLogSink.h"
#include "ScopedAssertRecorder.h"
#include "ScopedLogSink.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <limits>
#include <memory>
#include <thread>

using namespace reality::core;

namespace
{

DebugLine Line(double x, float duration = 0.0f)
{
    DebugLine line;
    line.m_start = {x, 0.0, 0.0};
    line.m_end = {x, 1.0, 0.0};
    line.m_style.m_duration = duration;
    return line;
}

void Add(DebugDrawQueue& queue, const DebugLine& line)
{
    queue.AddLines({&line, 1});
}

DebugDrawData Copy(const DebugDrawQueue& queue)
{
    DebugDrawData data;
    queue.CopyTo(data);
    return data;
}

} // namespace

TEST_CASE("DebugDrawQueue: the order, the durations and what is not finite")
{
    DebugDrawQueue queue;
    Add(queue, Line(1.0));
    Add(queue, Line(2.0, 1.0f));
    Add(queue, Line(3.0, 0.25f));
    Add(queue, Line(std::numeric_limits<double>::infinity()));
    Add(queue, Line(std::numeric_limits<double>::quiet_NaN()));
    DebugTriangle triangle;
    triangle.m_c.y = std::numeric_limits<double>::quiet_NaN();
    queue.AddTriangles({&triangle, 1});
    triangle.m_c.y = 1.0;
    queue.AddTriangles({&triangle, 1});

    DebugDrawData data = Copy(queue);
    REQUIRE(data.m_lines.size() == 3u);
    CHECK(data.m_triangles.size() == 1u);
    CHECK(data.m_lines[0].m_start.x == 1.0);
    CHECK(data.m_lines[2].m_start.x == 3.0);
    queue.CopyTo(data); // It adds at the end.
    CHECK(data.m_lines.size() == 6u);
    CHECK(data.m_lines[3].m_start.x == 1.0);

    queue.Advance(0.5f);
    data = Copy(queue);
    REQUIRE(data.m_lines.size() == 1u);
    CHECK(data.m_triangles.empty());
    CHECK(data.m_lines[0].m_start.x == 2.0);
    CHECK(data.m_lines[0].m_style.m_duration == 0.5f);
    queue.Advance(0.5f);
    CHECK(Copy(queue).m_lines.empty());

    // Also while paused: one without duration is seen in one frame only.
    Add(queue, Line(1.0));
    queue.Advance(0.0f);
    CHECK(Copy(queue).m_lines.empty());

    Add(queue, Line(1.0, 10.0f));
    queue.Clear();
    CHECK(Copy(queue).m_lines.empty());

    const ScopedAssertRecorder asserts;
    queue.Advance(-1.0f);
    CHECK(asserts.GetCount() == (REALITY_SHIPPING ? 0u : 1u));
}

TEST_CASE("DebugDrawQueue: the limit of primitives, with one warning")
{
    CVarRegistry& cvars = CVarRegistry::Get();
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    REQUIRE(cvars.SetFromText("r.DebugDraw.MaxPrimitives", "3", CVarLayer::Runtime) == CVarSetResult::Applied);

    DebugDrawQueue queue;
    const DebugLine lines[] = {Line(1.0), Line(2.0)};
    const DebugTriangle triangles[2]{};
    queue.AddLines(lines);
    queue.AddTriangles(triangles);
    queue.AddLines(lines);
    DebugDrawData data = Copy(queue);
    CHECK(data.m_lines.size() == 2u);
    CHECK(data.m_triangles.size() == 1u);
    CHECK(sink->m_entries.size() == 1u);

    // What is over frees its place.
    queue.Advance(1.0f);
    queue.AddLines(lines);
    CHECK(Copy(queue).m_lines.size() == 2u);

    REQUIRE(cvars.SetFromText("r.DebugDraw.MaxPrimitives", "-5", CVarLayer::Runtime) == CVarSetResult::Applied);
    queue.Clear();
    queue.AddLines(lines);
    CHECK(Copy(queue).m_lines.empty());
    CHECK(sink->m_entries.size() == 1u);
    REQUIRE(cvars.Clear("r.DebugDraw.MaxPrimitives", CVarLayer::Runtime) == CVarSetResult::Applied);
}

TEST_CASE("DebugDrawQueue: after the first frames it allocates nothing")
{
    DebugDrawQueue queue;
    DebugDrawData data;
    const auto frame = [&queue, &data] {
        queue.Advance(0.016f);
        for (int i = 0; i < 100; ++i)
        {
            Add(queue, Line(i, i % 10 == 0 ? 0.02f : 0.0f));
        }
        data.Clear();
        queue.CopyTo(data);
    };
    for (int i = 0; i < 4; ++i)
    {
        frame();
    }
    const std::size_t allocations = AllocationCounter::GetCount();
    for (int i = 0; i < 100; ++i)
    {
        frame();
    }
    CHECK(AllocationCounter::GetCount() == allocations);
}

// The contract: one queue for each thread, copied by its owner while the other thread waits.
TEST_CASE("DebugDrawQueue: the queue of another thread is copied after a barrier")
{
    DebugDrawQueue queue;
    DebugDrawQueue other;
    std::thread worker([&other] {
        for (int i = 0; i < 1000; ++i)
        {
            Add(other, Line(i));
        }
    });
    Add(queue, Line(-1.0));
    worker.join();

    DebugDrawData data = Copy(queue);
    other.CopyTo(data);
    REQUIRE(data.m_lines.size() == 1001u);
    CHECK(data.m_lines.back().m_start.x == 999.0);
}
