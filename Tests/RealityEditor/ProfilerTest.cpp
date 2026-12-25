#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityEditor/Profiler/FrameHistory.h>
#include <RealityEditor/Profiler/GpuTimingRequest.h>
#include <RealityEditor/Profiler/PassTimingHistory.h>
#include <RealityEditor/Profiler/ProfilerPanel.h>
#include <RealityEngine/Application/ApplicationFrame.h>
#include <RealityEngine/Stats/FrameStats.h>
#include <RealityRenderCore/RDG/RdgGroupTiming.h>

#include "AllocationCounter.h"
#include "EditorUiFixture.h"

#include <doctest/doctest.h>

#include <imgui.h>

#include <vector>

using namespace reality;
using namespace reality::core;
using namespace reality::editor;
using reality::rendercore::RdgGroupTiming;

TEST_CASE("Profiler: a history forgets the oldest value")
{
    FrameHistory history;
    CHECK(history.GetAverage() == 0.0f);
    CHECK(history.GetLast() == 0.0f);
    history.Add(100.0f);
    for (std::size_t i = 0; i < FrameHistory::kCapacity; ++i)
    {
        history.Add(i % 2 == 0 ? 1.0f : 3.0f);
    }
    CHECK(history.GetCount() == FrameHistory::kCapacity);
    CHECK(history.Get(0) == 1.0f);
    CHECK(history.GetLast() == 3.0f);
    CHECK(history.GetMax() == 3.0f);
    CHECK(history.GetAverage() == doctest::Approx(2.0f));
}

TEST_CASE("Profiler: a timed graph counts once, and its rows keep the order of the frame")
{
    PassTimingHistory passes;
    passes.Add(0, {});
    CHECK(passes.GetTotal().GetCount() == 0);

    const std::vector<RdgGroupTiming> first{{"Depth", 1, 1.0f}, {"Mip", 1, 0.5f}, {"Mip", 1, 0.25f}, {"Post", 3, 2.0f}};
    passes.Add(7, first);
    passes.Add(7, first);
    CHECK(passes.GetTotal().GetCount() == 1);
    CHECK(passes.GetTotal().GetLast() == doctest::Approx(3.75f));
    REQUIRE(passes.GetRows().size() == 3);
    CHECK(passes.GetRows()[1].m_history.GetLast() == doctest::Approx(0.75f)); // Both mips.
    CHECK(passes.GetRows()[2].m_passCount == 3);

    // Shadow is new, Mip is not in this graph and Empty has never cost anything.
    const std::vector<RdgGroupTiming> second{{"Depth", 1, 1.0f}, {"Shadow", 1, 4.0f}, {"Empty", 1, 0.0f}, {"Post", 3, 2.0f}};
    passes.Add(8, second);
    REQUIRE(passes.GetRows().size() == 4);
    CHECK(passes.GetRows()[1].m_name == "Shadow");
    CHECK(passes.GetRows()[1].m_history.GetAverage() == doctest::Approx(2.0f)); // Of the two graphs.
    CHECK(passes.GetRows()[2].m_name == "Mip");
    CHECK(passes.GetRows()[2].m_history.GetLast() == 0.0f);

    // Once it is 0 in all of its history, a row leaves.
    for (std::uint64_t graph = 9; graph < 9 + FrameHistory::kCapacity; ++graph)
    {
        passes.Add(graph, second);
    }
    CHECK(passes.GetRows().size() == 3);
}

TEST_CASE("Profiler: the request sets the CVars only while it measures, and respects those of others")
{
    CVarRegistry registry;
    const CVar<bool> timings("r.RDG.GpuTimings", false, "", CVarFlags::None, registry);
    CVar<bool> merge("r.RDG.MergePasses", true, "", CVarFlags::None, registry);
    {
        GpuTimingRequest request(registry);
        request.Set(true, true);
        CHECK(timings.Get());
        CHECK_FALSE(merge.Get());
        request.Set(true, false);
        CHECK(timings.Get());
        CHECK(registry.GetActiveLayer("r.RDG.MergePasses") == CVarLayer::Default);

        merge.Set(true, CVarLayer::Runtime); // Somebody else: neither changed nor cleared.
        request.Set(true, true);
        CHECK(merge.Get());
    }
    CHECK_FALSE(timings.Get());
    CHECK(registry.GetActiveLayer("r.RDG.GpuTimings") == CVarLayer::Default);
    CHECK(registry.GetActiveLayer("r.RDG.MergePasses") == CVarLayer::Runtime);
}

TEST_CASE_FIXTURE(EditorUiFixture, "Profiler: hidden, the panel turns the timings off; in both it does not allocate")
{
    CVarRegistry registry;
    const CVar<bool> timings("r.RDG.GpuTimings", false, "", CVarFlags::None, registry);
    ProfilerPanel panel(registry, nullptr);
    engine::FrameStats stats;
    stats.gpu = {{"Depth", 1, 1.0f}, {"A pass with a rather long name", 2, 3.0f}};
    std::uint64_t number = 0;
    const auto frames = [&](bool isVisible, int count) {
        for (int i = 0; i < count; ++i)
        {
            ++number;
            stats.graphNumber = number;
            stats.timedGraphNumber = number;
            const engine::ApplicationFrame frame{.m_number = number,
                                                 .m_elapsedSeconds = 0.016f,
                                                 .m_gameMilliseconds = 2.0f,
                                                 .m_stats = stats};
            panel.Update(frame, isVisible);
            Frame([&] {
                ImGui::SetNextWindowSize(ImVec2(1200.0f, 400.0f));
                ImGui::Begin("Profiler");
                if (isVisible)
                {
                    panel.Draw();
                }
                ImGui::End();
            });
        }
    };
    frames(false, 2);
    CHECK_FALSE(timings.Get());
    frames(true, 8);
    CHECK(timings.Get());
    std::size_t before = AllocationCounter::GetCount();
    frames(true, 4);
    CHECK(AllocationCounter::GetCount() == before);
    frames(false, 2);
    CHECK_FALSE(timings.Get());
    before = AllocationCounter::GetCount();
    frames(false, 4);
    CHECK(AllocationCounter::GetCount() == before);
}
