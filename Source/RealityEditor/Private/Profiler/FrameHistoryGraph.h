#pragma once

#include <imgui.h>

#include <span>

namespace reality::editor
{

class FrameHistory;

// Several FrameHistory as lines over the same axis, the last value at the right, with a dashed line at the target.
//
// Threads: the Game Thread, during a frame of Dear ImGui.
class FrameHistoryGraph
{
public:
    struct Line
    {
        const FrameHistory* m_history = nullptr; // Not null.
        ImVec4 m_color{};
    };

    // An item of the layout. target: milliseconds, positive; it is always inside of the axis, which starts at 0.
    static void Draw(std::span<const Line> lines, float target, const ImVec2& size);
};

} // namespace reality::editor
