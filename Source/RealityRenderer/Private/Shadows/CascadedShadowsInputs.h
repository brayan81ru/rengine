#pragma once

namespace reality::renderer
{

class GpuScene;
class MaterialPrograms;
class MeshTables;
class RelativeScene;
struct CullingSettings;
struct DirectionalLightProxy;
struct MeshletSettings;
struct SceneBufferIds;
struct SceneProxy;
struct StaticCasterChanges;

// What CascadedShadows needs of a frame. Nothing may change until the graph has been executed.
struct CascadedShadowsInputs
{
    const SceneProxy& scene; // With a camera.
    const RelativeScene& relative; // Built from scene.
    const GpuScene& gpuScene;
    const StaticCasterChanges& staticChanges; // Of the last GpuScene::Update.
    const SceneBufferIds& sceneBuffers; // Valid.
    const MeshTables& meshes;
    const MaterialPrograms& programs;
    const CullingSettings& culling; // Only forcedLod and isFrustumCulling. Shadows are always culled in the GPU.
    const MeshletSettings& meshlets; // Those of the main view.
    bool isUsingClusters = false; // The one given to GpuScene::Update.
    float receiverError = 0.0f; // ShadowConstants::receiverError: 1 / CullingView::errorScale of the main view.
    const DirectionalLightProxy* light = nullptr; // Of CascadedShadows::FindLight. nullptr: no shadows.
};

} // namespace reality::renderer
