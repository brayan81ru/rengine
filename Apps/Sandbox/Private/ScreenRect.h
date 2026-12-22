#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::sandbox
{

// Rectangle in screen coordinates of the window, the unit of the mouse: origin top left, +Y down.
struct ScreenRect
{
    glm::vec2 position{0.0f, 0.0f};
    glm::vec2 size{0.0f, 0.0f};

    bool Contains(glm::vec2 point) const noexcept
    {
        return point.x >= position.x && point.y >= position.y && point.x < position.x + size.x &&
               point.y < position.y + size.y;
    }
};

} // namespace reality::sandbox
