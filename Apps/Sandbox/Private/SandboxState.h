#pragma once

#include "SandboxView.h"

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::sandbox
{

// What the user controls.
struct SandboxState
{
    SandboxView view = SandboxView::Scene;
    // Of the 2D view.
    float hue = 0.0f;        // Of the background, in degrees, [0, 360).
    float saturation = 0.0f; // [0, 1].
    float brightness = 0.0f; // [0, 1].
    // Center of the large image, as a fraction of the window from its center, +Y down.
    glm::vec2 imageOffset{0.0f, 0.0f};
    float imageScale = 1.0f;
    std::uint32_t selected = 0; // Texture of the gallery.
};

} // namespace reality::sandbox
