#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Formats/AssetId.h>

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

struct RenderAssetsState;

// Puts another file in the place of a tracked one without a frame without it, see RenderAssets.
//
// Stateless: what is pending is in the next of the entries. Threads: the Game Thread.
class AssetReplacement
{
public:
    AssetReplacement() = delete;

    // See RenderAssets::Reload.
    static void Reload(RenderAssetsState& state, core::AssetLoader& loader, std::span<const core::AssetId> changed);

    // The material, if it is tracked, is from file from now on.
    static void Replace(RenderAssetsState& state, core::AssetId material,
                        core::AssetHandle<core::MaterialView> file);

    // Once all the new files and what they need are ready, adds to updates the release and the load of what changes.
    // Does not allocate if nothing is pending.
    static void Apply(RenderAssetsState& state, renderer::SceneAssetUpdates& updates);

private:
    // Releases those marked, instances first, and loads them again, masters first.
    static void SwapMaterials(RenderAssetsState& state, renderer::SceneAssetUpdates& updates);
};

} // namespace reality::engine
