#pragma once

#include <RealityEditor/Profiler/FrameHistory.h>
#include <RealityEditor/Profiler/GpuTimingRequest.h>
#include <RealityEditor/Profiler/PassTimingHistory.h>
#include <RealityRHI/Device/GpuMemoryStats.h>

#include <optional>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::engine
{
struct ApplicationFrame;
}

namespace reality::rhi
{
class Device;
}

namespace reality::editor
{

// The content of the panel "Profiler", with what the engine already measures:
//
//   Frame      Graphs of the frame, the Game Thread, the Render Thread and the GPU: last, average and maximum.
//   GPU        A row for each group of PassTimingHistory, sorted by the graph or by cost. "Each Pass" stops merging them.
//   Scene      SceneRendererStats: objects, culled, draws, triangles, lights and shadows, and the assets that are loaded.
//   Memory     GpuMemoryStats, or that this device does not tell it, and that of the ray tracing meshes.
//
// They are the times of the editor with the size of its viewport, interface included, and the panel says so: those of the
// game are measured in it. There is no time of the CPU for each pass: the engine does not measure it.
//
// CVars: sys.Editor.Profiler.EachPass (defaults to false) and .SortByCost (defaults to true).
//
// Ownership: the application, which adds it to PanelHost as "profiler", hidden by default. Threads: the Game Thread.
class ProfilerPanel
{
public:
    // device: null, as in the tests, has no memory to show. Both must outlive it.
    ProfilerPanel(core::CVarRegistry& registry, const rhi::Device* device) noexcept;

    ProfilerPanel(const ProfilerPanel&) = delete;
    ProfilerPanel& operator=(const ProfilerPanel&) = delete;

    // Once per frame, also while it is hidden: then it measures nothing, keeps nothing and costs nothing.
    // isVisible: of the panel, in the previous frame.
    void Update(const engine::ApplicationFrame& frame, bool isVisible);

    void Draw(); // The content of its window. Of the last Update.

private:
    const rhi::Device* m_device;
    GpuTimingRequest m_timings;
    FrameHistory m_frame;
    FrameHistory m_gameThread;
    FrameHistory m_renderThread;
    PassTimingHistory m_passes;
    std::optional<rhi::GpuMemoryStats> m_memory; // Asked for once per second.
    const engine::ApplicationFrame* m_lastFrame = nullptr; // Valid until the end of the frame of Update.
    float m_memorySeconds = 0.0f; // Until it is asked for again.
    bool m_isPaused = false; // By the user: the histories stay.
};

} // namespace reality::editor
