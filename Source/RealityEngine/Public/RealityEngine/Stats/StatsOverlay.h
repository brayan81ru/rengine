#pragma once

#include <array>
#include <cstddef>

namespace reality::engine
{

struct FrameStats;

// A window of Dear ImGui with the frames per second, the history of the frame time, the numbers of the renderer and the
// time of each group of passes on the GPU. It can be moved and collapsed, and does not take the focus when it appears.
//
// CVar sys.Stats.Visible, read by every Draw: whether it is shown. The window has a button that closes it, which sets
// it to false. Defaults to true.
//
// Ownership: the application.
// Threads: the Game Thread, between ImGuiSession::BeginFrame and EndFrame.
class StatsOverlay
{
public:
    // Once per frame, also while it is hidden. seconds: of the frame, without limits nor scale.
    void Draw(const FrameStats& stats, float seconds);

private:
    static constexpr std::size_t kHistoryFrames = 120;

    std::array<float, kHistoryFrames> m_milliseconds{}; // Circular.
    std::size_t m_next = 0;
};

} // namespace reality::engine
