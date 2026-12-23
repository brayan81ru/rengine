#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityRenderer/Scene/MaterialParameterChange.h>

#include <vector>

namespace reality::renderer
{

// The assets that the scene starts and stops using in a frame. The renderer creates and releases with it the GPU
// resources, which it finds by AssetId. Every handle is Ready.
//
// These are changes, not the whole state, so each one must be applied exactly once and in order: also in the
// frames that are not drawn, such as while the window is minimized. RenderThread skips no frame.
//
// Within a frame, first the releases, then the loads and then the changes of parameters, each list in its order. An asset
// that is released and loaded is loaded again.
//
// A material is announced after, or together with, its textures. If one of them is missing, because its load
// failed, the renderer uses its default texture for that kind.
//
// An instance is announced after its master: before it in loadedMaterials if it is in the same frame. It is released
// before it, also within releasedMaterials.
struct SceneAssetUpdates
{
    std::vector<core::AssetId> releasedMeshes;
    std::vector<core::AssetId> releasedMaterials;
    std::vector<core::AssetId> releasedTextures;

    std::vector<core::AssetHandle<core::TextureView>> loadedTextures;
    std::vector<core::AssetHandle<core::MaterialView>> loadedMaterials;
    std::vector<core::AssetHandle<core::MeshView>> loadedMeshes;

    std::vector<MaterialParameterChange> materialParameters; // Of materials announced in this frame or before.

    // Keeps the memory of the vectors.
    void Clear() noexcept
    {
        releasedMeshes.clear();
        releasedMaterials.clear();
        releasedTextures.clear();
        loadedTextures.clear();
        loadedMaterials.clear();
        loadedMeshes.clear();
        materialParameters.clear();
    }
};

} // namespace reality::renderer
