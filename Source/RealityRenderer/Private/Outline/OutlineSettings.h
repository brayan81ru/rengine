#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// The r.Outline.* CVars of a frame, already limited to their ranges. See SceneRenderer.
struct OutlineSettings
{
    static constexpr float kMaxThickness = 64.0f;

    float thickness = 0.0f; // Pixels. Zero: no outline.
    glm::vec4 color{1.0f}; // Linear, not premultiplied.
    glm::vec4 occludedColor{1.0f};

    // Call it only in frames with a selection: the colors are strings, which CVar copies with a lock. They are short,
    // so they do not allocate.
    static OutlineSettings FromCVars();

    // Passes of the jump flood. The steps are the powers of two down to 1, whose sum must reach thickness plus the pixel
    // of the antialiasing: ceil(log2(thickness + 2)) passes. And one more with step 1, which corrects almost all its
    // errors. Zero without outline.
    std::uint32_t GetJumpPassCount() const noexcept;
};

} // namespace reality::renderer
