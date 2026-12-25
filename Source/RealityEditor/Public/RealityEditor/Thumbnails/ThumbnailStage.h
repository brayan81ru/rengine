#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityEditor/Thumbnails/ThumbnailStageStatus.h>

#include <cstdint>
#include <memory>

namespace reality::engine
{
struct OffscreenViewProxy;
}

namespace reality::editor
{

class SceneSession;

// What the thumbnail of an asset shows, drawn by the renderer of the game:
//
//   Material   PreviewStage, on a sphere, as the material editor starts.
//   Mesh       PreviewStage, seen as PreviewViewport::FrameAsset does but closer, as the material. It shows a point until its
//              bounds are known.
//   Texture    A 2D one, whole, with TexturePreviewProxy: with its alpha over a checkerboard, a normal map with its Z, an HDR
//              one with the exposure 0. The image has its aspect. A cube, an array or a 3D one fails.
//   Font       sys.Editor.Thumbnails.FontText ("Aa" by default), with renderer::TextLayout over a plain color.
//
// The others have no thumbnail: a scene and a prefab would need the whole of their assets.
//
// Ownership: AssetThumbnails. Threads: the Game Thread.
class ThumbnailStage
{
public:
    ThumbnailStage();
    ~ThumbnailStage();

    ThumbnailStage(const ThumbnailStage&) = delete;
    ThumbnailStage& operator=(const ThumbnailStage&) = delete;

    static bool CanShow(core::AssetType type) noexcept;

    void Show(core::AssetId asset, core::AssetType type); // CanShow (asserted). Starts again also with the same asset.
    void Clear(); // Releases the asset.

    // Fills the scene or the texture, the extent and m_isComplete of view, not the request. After SceneSession::Extract or
    // ExtractPreview in the same frame, in every frame until the image arrives, also while it loads: this is what loads it.
    // size: of the longest side.
    ThumbnailStageStatus Extract(SceneSession& session, std::uint32_t size, engine::OffscreenViewProxy& view);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::editor
