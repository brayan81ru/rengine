#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Application/LoadProgress.h>
#include <RealityEngine/RenderBridge/RenderMeshInfo.h>

#include <cstddef>
#include <memory>
#include <span>

namespace reality::core
{
class AssetLoader;
}

namespace reality::renderer
{
struct SceneAssetUpdates;
}

namespace reality::engine
{

class MaterialParameters;

// Loads the assets that the scene draws, tells the renderer when it can use them, and when nobody uses them.
//
// In every frame: Update once, and then Use* for everything that is drawn. The first use starts the load, of the
// textures and the master of a material too. Once an asset is announced its handle is dropped: from there on, the memory is the
// one of the GPU.
//
// A load that fails is not tried again while the asset is in use. AssetLoader has logged it. An instance of a material
// also fails, logged as an error, if its master fails or is not a master: another instance, or itself.
//
// Another file takes the place of an announced one (Reload, or a draft of a material) without a frame without it: the
// current one is kept until the new one and what it needs are ready. Then all the replacements are swapped in one
// Update, whatever the budget: released and loaded in the same SceneAssetUpdates, a master before its instances.
// The materials that use a replaced texture or master are announced again. A new file that cannot be loaded changes
// nothing.
//
// A master is announced before its instances and released after them, and stays loaded while one of them is in use.
//
// CVar r.Loading.UploadBudgetMB, read by every Update: MiB of textures and meshes that one Update announces, so that
// their copies and acceleration structures are spread over frames. At least one is always announced. Defaults to 32.
//
// CVar r.RenderAssets.RetainedFrames, read by every Update: frames without use after which an asset is released,
// so that hiding something for a moment does not load it again. Defaults to 300, at least 1.
//
// Ownership: SceneExtractor.
// Lifetime: the AssetLoader must outlive it. When it is destroyed the renderer keeps what was announced: whoever
// makes another one for the same renderer must release it all there first.
// Threads: the Game Thread. It never waits for a load.
class RenderAssets
{
public:
    explicit RenderAssets(core::AssetLoader& loader);
    ~RenderAssets();

    RenderAssets(const RenderAssets&) = delete;
    RenderAssets& operator=(const RenderAssets&) = delete;

    // Starts a frame: adds to updates what has finished loading and what is released, with the rules of
    // SceneAssetUpdates. The order within each list is the one of the first uses, not the one of the loads.
    void Update(renderer::SceneAssetUpdates& updates);

    // The assets in use, and those of them that are not announced nor failed yet. Without those that only views have used.
    LoadProgress GetProgress() const noexcept;

    // The Use* in between are of another view of the frame, such as a thumbnail, for which nobody waits: EndView gives
    // the progress of only what they used, with what that needs. After Update; not nested.
    void BeginView() noexcept;
    LoadProgress EndView() noexcept;

    // Loads from loader from now on, such as when the assets have been cooked again, and reads again only those in
    // use that are in changed. Those still loading or failed are tried again. loader must outlive this object; the
    // previous one may be destroyed afterwards. The values of the materials and the drafts are kept.
    void Reload(core::AssetLoader& loader, std::span<const core::AssetId> changed);

    // The .rmat in memory takes the place of the one of the loader, until ClearMaterialDraft: also for the uses to
    // come. false, with the reason logged, and nothing changes, if the bytes are not a .rmat. material: not zero.
    bool SetMaterialDraft(core::AssetId material, std::span<const std::byte> bytes);
    void ClearMaterialDraft(core::AssetId material);

    // nullptr while it cannot be drawn: loading, or failed. Valid until the next Update. mesh: not zero (asserted).
    const RenderMeshInfo* UseMesh(core::AssetId mesh);

    // What UseMesh would give, without using it: nothing is loaded nor kept for this. For tools.
    const RenderMeshInfo* FindMesh(core::AssetId mesh) const;

    // The same id if it can be used, or zero, which is the default material, while it loads, if it failed or if it
    // is zero.
    core::AssetId UseMaterial(core::AssetId material);

    // The values that the game gives to the materials. Update sends them.
    MaterialParameters& GetMaterialParameters() noexcept;

    // For textures that are not of a material, such as the one of the sky. The same id if it can be used, or zero
    // while it loads, if it failed or if it is zero.
    core::AssetId UseTexture(core::AssetId texture);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::engine
