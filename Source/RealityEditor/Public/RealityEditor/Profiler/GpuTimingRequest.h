#pragma once

namespace reality::core
{
class CVarRegistry;
}

namespace reality::editor
{

// Turns on r.RDG.GpuTimings while somebody looks at the times, so that they cost nothing the rest of the time. Optionally it
// also turns off r.RDG.MergePasses, to time each pass by itself: the frame is then a little slower than that of the game.
//
// It writes the Runtime layer, which is neither saved nor in the project, and clears it at the end. A CVar that somebody
// else had put in that layer, such as the CVar panel, is left as it was and is not cleared.
//
// Ownership: ProfilerPanel. The registry must outlive it. Threads: the Game Thread.
class GpuTimingRequest
{
public:
    explicit GpuTimingRequest(core::CVarRegistry& registry) noexcept
        : m_registry(registry)
    {
    }
    ~GpuTimingRequest(); // As Set(false, false).

    GpuTimingRequest(const GpuTimingRequest&) = delete;
    GpuTimingRequest& operator=(const GpuTimingRequest&) = delete;

    // Costs nothing if they are the same as in the last call.
    void Set(bool isMeasuring, bool isEachPass);

private:
    core::CVarRegistry& m_registry;
    bool m_isMeasuring = false; // This object wrote r.RDG.GpuTimings.
    bool m_isEachPass = false; // And r.RDG.MergePasses.
    bool m_isMeasuringAsked = false; // Of the last Set.
    bool m_isEachPassAsked = false;
};

} // namespace reality::editor
