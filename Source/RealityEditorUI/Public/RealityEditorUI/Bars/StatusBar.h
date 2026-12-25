#pragma once

#include <functional>
#include <vector>

namespace reality::editorui
{

// The bar at the bottom, in the small font. Each part of the editor adds its own item.
//
// Ownership: the application. What the functions capture must outlive it. Threads: the Game Thread.
class StatusBar
{
public:
    StatusBar() = default;

    StatusBar(const StatusBar&) = delete;
    StatusBar& operator=(const StatusBar&) = delete;

    // draw: one line of widgets. In the order of the calls, from the left edge, or against the right one. The right ones
    // are cut first if the window is narrow.
    void AddLeft(std::function<void()> draw);
    void AddRight(std::function<void()> draw);

    // With the scale of the interface. For whoever divides the window.
    static float GetHeight();

    // Once per frame of Dear ImGui, outside of any window, at the bottom of the main viewport.
    void Draw();

private:
    std::vector<std::function<void()>> m_left;
    std::vector<std::function<void()>> m_right;
    float m_rightWidth = 0.0f; // Measured by the last Draw.
};

} // namespace reality::editorui
