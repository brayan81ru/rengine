#pragma once

namespace reality::renderer
{

class GpuScene;
class MaterialPrograms;
class MeshTables;
class RelativeScene;
struct CullingSettings;
struct MeshletSettings;
struct SceneBufferIds;
struct SceneProxy;
struct StaticCasterChanges;

// What LocalShadows needs of a frame. Nothing may change until the graph has been executed.
struct LocalShadowsInputs
{
    const SceneProxy& scene; // With a camera.
    const RelativeScene& relative; // Built from scene.
    const GpuScene& gpuScene;
    const StaticCasterChanges& staticChanges; // Of the last GpuScene::Update.
    const SceneBufferIds& sceneBuffers;
    const MeshTables& meshes;
    const MaterialPrograms& programs;
    const CullingSettings& culling; // Only forcedLod, isFrustumCulling and maxErrorPixels.
    const MeshletSettings& meshlets; // Those of the main view.
    bool isUsingClusters = false; // The one given to GpuScene::Update.
    float focalPixels = 1.0f; // Of LocalShadowPlanner::Update.
    bool canDraw = false; // The scene is in the GPU and ShadowDepthPass::Update worked. Otherwise there are no shadows.
};

} // namespace reality::renderer
