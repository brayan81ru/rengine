#pragma once

#include <RealityEditor/Thumbnails/AssetThumbnailsDesc.h>
#include <RealityEditor/Thumbnails/ThumbnailView.h>

#include <memory>

namespace reality::engine
{
struct OffscreenViewProxy;
}

namespace reality::editor
{

class SceneSession;
struct AssetCatalogEntry;

// The thumbnails of the assets that are on the screen: from memory, from the disk or, one at a time, drawn. As the ones of the
// previous editor of the author (C) Brayan Rivas.
//
//   thumbnails.Update();
//   const ThumbnailView view = thumbnails.Get(entry);                    // In the browser and in AssetPicker.
//   ... session.Extract(...) ...
//   thumbnails.Extract(session, canDraw, proxy.m_offscreen);
//
// Only what is asked for with Get is made, the last asked first, so scrolling fast does not leave a queue behind. When the
// key of an asset changes (ThumbnailKey), its image stays until the new one is there. One that fails keeps the icon until its
// key changes: it is not tried again.
//
// CVars:
// - sys.Editor.Thumbnails.Enabled: defaults to true. Without it, the icons.
// - sys.Editor.Thumbnails.Size: pixels of the longest side, from 64 to ThumbnailImage::kMaxSide. Defaults to 256.
// - sys.Editor.Thumbnails.IdleFrames: frames without drawing between two thumbnails, so that the editor stays fluid in a slow
//   GPU. Defaults to 0.
// - sys.Editor.Thumbnails.UploadsPerFrame: images given to the GPU in a frame. Defaults to 8, at least 1.
// - sys.Editor.Thumbnails.MemoryMB: of the images in the GPU. Defaults to 64. The least recently drawn go first, and those of
//   the last frame never do, so it can be passed while they are all visible.
// - sys.Editor.Thumbnails.DiskMB and .FontText: see ThumbnailDiskCache and ThumbnailStage.
//
// Ownership: the application, before the panels that use it. Threads: the Game Thread.
class AssetThumbnails
{
public:
    explicit AssetThumbnails(AssetThumbnailsDesc desc);
    ~AssetThumbnails();

    AssetThumbnails(const AssetThumbnails&) = delete;
    AssetThumbnails& operator=(const AssetThumbnails&) = delete;

    // Once per frame, before any Get and between ImGuiSession::BeginFrame and EndFrame: takes what the disk and the renderer
    // have finished, and releases what does not fit.
    void Update();

    // Asks for it. Only of what is visible: a clipped list calls it for the rows that it draws. Cheap, and never blocks.
    ThumbnailView Get(const AssetCatalogEntry& entry);

    // After SceneSession::Extract or ExtractPreview of the same frame, exactly once: the request that is being drawn, if any,
    // or view without one.
    //
    // canDraw: false while an open document has material changes that are not saved. Drafts and live parameters replace the
    // cooked material everywhere, so an image made then would be of something else. What was made before is still shown.
    void Extract(SceneSession& session, bool canDraw, engine::OffscreenViewProxy& view);

    // Something is being read or drawn. For --screenshot, which waits.
    bool IsBusy() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::editor
