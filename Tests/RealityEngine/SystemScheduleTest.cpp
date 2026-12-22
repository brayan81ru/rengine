#include <RealityEngine/Scene/SystemSchedule.h>
#include <RealityEngine/Scene/World.h>

#include "RecordingSystem.h"
#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

using namespace reality::engine;

namespace
{

void Fill(SystemSchedule& schedule, std::vector<std::string>& log)
{
    const auto add = [&](const char* name, SystemPhase phase, std::int32_t order)
    { schedule.Add(std::make_unique<RecordingSystem>(name, log), phase, order); };
    add("render", SystemPhase::PreRender, -100);
    add("tieA", SystemPhase::Update, 5);
    add("late", SystemPhase::Update, 10);
    add("tieB", SystemPhase::Update, 5);
    add("input", SystemPhase::PreUpdate, 100);
    add("early", SystemPhase::Update, -1);
    add("tieC", SystemPhase::Update, 5);
    add("camera", SystemPhase::PostUpdate, 0);
}

} // namespace

TEST_CASE("SystemSchedule runs by phase, order and call to Add, and stops in reverse")
{
    const std::vector<std::string> expected{"input", "early", "tieA", "tieB", "tieC", "late", "camera", "render"};
    std::vector<std::string> log;
    World world;
    {
        SystemSchedule schedule;
        Fill(schedule, log);
        const std::vector<std::string_view> names = schedule.GetNames();
        CHECK(std::vector<std::string>(names.begin(), names.end()) == expected);

        schedule.Start(world);
        for (std::size_t phase = 0; phase < kSystemPhaseCount; ++phase)
        {
            schedule.Run(static_cast<SystemPhase>(phase), world, FrameTime{});
        }
        schedule.Stop(world);
        schedule.Stop(world); // Not started: nothing.
    }

    std::vector<std::string> events;
    for (const char* event : {":start", ":update"})
    {
        for (const std::string& name : expected)
        {
            events.push_back(name + event);
        }
    }
    for (const char* event : {":stop", ":destroy"})
    {
        for (auto name = expected.rbegin(); name != expected.rend(); ++name)
        {
            events.push_back(*name + event);
        }
    }
    CHECK(log == events);
}

TEST_CASE("SystemSchedule asserts when it is changed or run in the wrong state")
{
    std::vector<std::string> log;
    World world;
    SystemSchedule schedule;
    ScopedAssertRecorder recorder;
    schedule.Run(SystemPhase::Update, world, FrameTime{});
#if !REALITY_SHIPPING
    CHECK(recorder.GetCount() == 1);
#endif
    CHECK(log.empty());
}
