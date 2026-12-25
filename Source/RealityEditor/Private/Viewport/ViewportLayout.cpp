#include <RealityEditor/Viewport/ViewportLayout.h>

#include <algorithm>

namespace reality::editor
{

ViewportLayout ViewportLayout::Compute(const ImVec2& position, const ImVec2& size, float tabHeight, float actionHeight,
                                       float toolbarHeight) noexcept
{
    ViewportLayout layout;
    const float width = std::max(size.x, 0.0f);
    float y = position.y;
    float left = std::max(size.y, 0.0f);
    const auto take = [&](float height) {
        const float taken = std::clamp(height, 0.0f, left);
        const Rect rect{ImVec2(position.x, y), ImVec2(width, taken)};
        y += taken;
        left -= taken;
        return rect;
    };
    layout.tabs = take(tabHeight);
    layout.actions = take(actionHeight);
    layout.toolbar = take(toolbarHeight);
    layout.content = take(left);
    return layout;
}

} // namespace reality::editor
