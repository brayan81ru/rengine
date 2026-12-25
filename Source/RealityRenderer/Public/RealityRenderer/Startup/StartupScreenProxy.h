#pragma once

#include <RealityRenderer/Startup/StartupScreenStyle.h>

#include <nvrhi/nvrhi.h>

namespace reality::renderer
{

// What StartupScreen shows.
struct StartupScreenProxy
{
    float progress = 0.0f; // In [0, 1].
    StartupScreenStyle style{};

    // 2D textures with their contents already uploaded, which can be read by a pixel shader without a transition of the graph
    // (keepInitialState). nullptr: only the color, and no logo.
    nvrhi::TextureHandle background{}; // It covers the output: what does not fit in its shape is cut.
    nvrhi::TextureHandle logo{}; // Its opacity is used, not premultiplied.
};

} // namespace reality::renderer
