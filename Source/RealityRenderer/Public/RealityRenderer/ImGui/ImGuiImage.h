#pragma once

#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderer/ImGui/ImGuiTextureId.h>

namespace nvrhi
{
class ITexture;
}

namespace reality::renderer
{

// What an external ImGuiTextureId shows in a frame. See ImGuiRenderer::AddPass.
//
// At most one of texture and asset (asserted). With neither, the image exists but there is nothing to show yet, such as
// an asset that is still loading: it is not drawn, and that is not a mistake.
//
// Either one must be a 2D texture, neither an array nor multisampled, with a color format that the device can filter.
// The format says how its values are shown:
// - sRGB and floating point formats have linear values. What is above 1 is clamped: tone mapping is up to whoever
//   writes the texture.
// - The others are shown as they are: the codes of the texture are the ones of the screen. This is right for an image
//   that already has the curve of sRGB, as SceneRenderer writes it to an output that is not sRGB, and shows the data of
//   a normal map.
struct ImGuiImage
{
    ImGuiTextureId id = ImGuiTextureId::Invalid; // IsExternal (asserted).

    // A texture of the graph given to AddPass, which declares that it is read.
    rendercore::RdgTextureId texture = rendercore::RdgTextureId::Invalid;

    // A texture that is always in the ShaderResource state, such as SceneRenderer::FindTexture. It must live until the
    // graph has been executed.
    nvrhi::ITexture* asset = nullptr;

    // Ignores its alpha. For the image of a scene, where it does not mean opacity.
    bool isOpaque = false;
};

} // namespace reality::renderer
