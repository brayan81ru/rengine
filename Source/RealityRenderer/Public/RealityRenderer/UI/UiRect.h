#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// A rectangle of the screen, in pixels of the output: from its top left corner, with +Y down. Or of a texture, in
// texture coordinates, with the same axes.
struct UiRect
{
    glm::vec2 position{0.0f}; // Top left.
    glm::vec2 size{0.0f};

    // Larger than any screen: does not clip anything.
    static UiRect Everything() noexcept { return {glm::vec2(-1.0e6f), glm::vec2(2.0e6f)}; }
};

} // namespace reality::renderer
