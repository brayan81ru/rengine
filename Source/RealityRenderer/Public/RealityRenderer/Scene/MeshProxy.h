#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Aabb.h>
#include <RealityCore/Math/WorldTransform.h>

#include <cstdint>

namespace reality::renderer
{

// A mesh of the scene, as the Render Thread sees it. See SceneProxy.
struct MeshProxy
{
    core::WorldTransform world; // In double: RelativeScene is who converts it.
    core::Aabb localBounds; // Of all its LODs, in mesh space. Not empty.
    core::AssetId mesh; // Already announced in SceneAssetUpdates.

    // Range of SceneProxy::materials: one for each MeshView::GetMaterialSlots, in the same order.
    std::uint32_t firstMaterial = 0;
    std::uint32_t materialCount = 0;

    // Mandatory. The same in every frame and not shared with another mesh of the scene (asserted), to recognize it
    // between frames: its place in the GPU, motion, selection. Opaque, it leads nowhere.
    std::uint64_t objectId = 0;

    bool isSelected = false; // Drawn with an outline, see r.Outline.* in SceneRenderer.
};

} // namespace reality::renderer
