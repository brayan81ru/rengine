#pragma once

#include <RealityEngine/Stats/FrameStats.h>

#include <mutex>

namespace reality::engine
{

// Takes the last FrameStats from the Render Thread to the Game Thread, the way that ProxyBuffer does not go. Neither
// waits for a frame of the other: the lock only covers a small copy.
//
// Ownership: the application. It must outlive the RenderThread.
// Threads: Publish on the Render Thread, Read on the Game Thread.
class FrameStatsExchange
{
public:
    // Replaces the previous ones, whether they were read or not.
    void Publish(const FrameStats& stats)
    {
        const std::lock_guard lock(m_mutex);
        m_stats = stats;
    }

    // Copies into stats, to reuse its memory. The same as before if nothing new was published.
    void Read(FrameStats& stats) const
    {
        const std::lock_guard lock(m_mutex);
        stats = m_stats;
    }

private:
    mutable std::mutex m_mutex;
    FrameStats m_stats;
};

} // namespace reality::engine
