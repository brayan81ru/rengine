#pragma once

#include <RealityEngine/Stats/FrameStats.h>

#include <cstdint>

namespace reality::engine
{

// What IFrameObserver receives of a frame that was drawn. Valid only during the call.
struct FrameReport
{
    std::uint64_t m_tag = 0; // FrameProxy::m_tag.
    const FrameStats& m_stats;
    std::uint64_t m_graphNumber = 0; // Of this frame, see rendercore::RdgGpuTimer.
    std::uint64_t m_timedGraphNumber = 0; // Of the older frame that m_stats.gpu is of.
    bool m_hasScene = false; // It drew meshes and sky.
    bool m_isPresented = false;
};

} // namespace reality::engine
