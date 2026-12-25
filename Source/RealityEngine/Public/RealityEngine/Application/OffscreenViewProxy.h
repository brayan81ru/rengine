#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderer/Preview/TexturePreviewProxy.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <cstdint>
#include <optional>

namespace reality::engine
{

// A second image drawn in the same frame, which is not shown but comes back to the Game Thread as an OffscreenImage: the
// thumbnail of an asset. FrameProxy carries it and OffscreenView draws it. Empty in a game.
//
// The client repeats the same request in every frame until its image arrives: a frame may not be drawn, and the temporal
// effects and the pipelines of a scene need several.
struct OffscreenViewProxy
{
    std::uint64_t m_request = 0; // Never used before in the session. 0: nothing to draw. Another one abandons the previous.

    // Everything that it shows is loaded: what is not ready would be missing in the image. The frames before that are
    // drawn too, but none of them is the result.
    bool m_isComplete = false;

    rhi::Extent2D m_extent{}; // Pixels of the image. Not empty with a request.

    // By SceneExtractor::ExtractView. Without camera, its UI over a plain color. Its assets are empty: those of all the
    // worlds of the frame are in FrameProxy::m_scene.
    renderer::SceneProxy m_scene{};

    std::optional<renderer::TexturePreviewProxy> m_texture{}; // Instead of m_scene.

    void Clear() noexcept // Keeps the memory of the vectors.
    {
        m_request = 0;
        m_isComplete = false;
        m_extent = {};
        m_scene.Clear();
        m_texture.reset();
    }
};

} // namespace reality::engine
