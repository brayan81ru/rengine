#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/Preview/TexturePreviewChannel.h>

#include <cstdint>

namespace reality::renderer
{

// A cooked texture as the texture editor shows it: the same resource that the materials sample, never a decoded copy of the
// source, so the blocks of the compression are seen. engine::FrameProxy carries it, and SceneRenderer::AddTexturePreviewPass
// draws it instead of the scene (Ticket E.19c).
//
// Data are shown as they are stored and colors as they look, both without tone mapping. HDR is multiplied by the exposure
// and clamped.
struct TexturePreviewProxy
{
    core::AssetId texture{}; // 2D, of ApplyAssets. If it is not there, only the background is drawn.
    std::uint32_t mip = 0; // Clamped to those of the texture. It takes the same place as mip 0.
    TexturePreviewChannel channel = TexturePreviewChannel::Rgb;

    glm::vec2 origin{0.0f}; // Of the texture in the image: pixels, +Y down.
    glm::vec2 size{0.0f}; // Of the texture in the image, in pixels. Positive.

    float exposureStops = 0.0f; // Of the linear value: multiplies it by 2^x.
    bool isLinearFiltered = false; // Otherwise, the texels.
    bool isTiled = false; // Repeats it over all the image, to see its seams.

    glm::vec3 background{0.05f}; // Linear. What the texture does not cover.
};

} // namespace reality::renderer
