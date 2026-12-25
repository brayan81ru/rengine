#pragma once

#include <RealityRHI/Platform/WindowEvent.h>

#include <chrono>
#include <cstdint>
#include <span>

namespace reality::engine
{

struct FrameStats;

// What ApplicationHost gives to its client in each frame. Valid only during IApplicationClient::Update.
struct ApplicationFrame
{
    std::uint64_t m_number = 0; // Starts at 1.
    std::chrono::steady_clock::time_point m_now{}; // For GameLoop::Tick.
    float m_elapsedSeconds = 0.0f; // Since the previous frame, without limit.
    float m_gameMilliseconds = 0.0f; // The Game Thread in the previous frame, without the wait for the Render Thread.
    std::span<const rhi::WindowEvent> m_events{}; // Of this frame. The input system is updated after them, by the client.
    bool m_isCloseRequested = false; // Of the window. The client decides.
    const FrameStats& m_stats; // Of the last frame that the Render Thread has finished.
};

} // namespace reality::engine
