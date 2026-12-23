#pragma once

#include "../RealityCore/FakeAssetSource.h"
#include "../RealityCore/TestAssets.h"
#include "CoreMaterials.h"
#include "Culling/CpuCulling.h"
#include "Culling/CullingView.h"
#include "FakeRendererContext.h"
#include "GpuScene/GpuScene.h"
#include "MaterialBuilder.h"
#include "Resources/SceneResources.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// A GpuScene with its culling and its resources, without a GPU: the buffers are in memory. The meshes are as TestMesh,
// whose LOD 0 has a submesh for each of its two materials and LOD 1 only the first one, with an error of 0.5 m.
struct GpuSceneFixture
{
    GpuSceneFixture();

    // They take effect in the next Update. The name gives the id, so repeating it loads the asset again.
    reality::core::AssetId AddMesh(const std::string& name, const TestMesh& mesh = {});
    reality::core::AssetId AddMaterial(const std::string& name, const MaterialBuilder& material);

    // With an objectId of its own.
    reality::renderer::MeshProxy& Add(reality::core::AssetId mesh, reality::core::AssetId first,
                                      reality::core::AssetId second,
                                      const glm::dvec3& position = {0.0, 0.0, -5.0});

    // Applies the assets, updates the scene and runs the culling.
    void Update();
    void Update(const reality::renderer::CullingView& culling);

    // The instance of a proxy.
    const reality::renderer::GpuInstanceData& GetInstance(std::size_t proxy) const;
    // The draws of the results of the culling, in the order of the commands.
    struct Draw
    {
        std::uint32_t variant = 0; // All of Core_PBR.
        std::uint32_t firstIndex = 0;
        std::uint32_t slot = 0;
        std::uint32_t material = 0;
        std::uint32_t lod = 0;
        bool operator==(const Draw&) const = default;
    };
    std::vector<Draw> GetDraws() const;

    std::uint32_t IndexOf(reality::core::AssetId material) const;
    const reality::renderer::GpuMesh& GetMesh(reality::core::AssetId mesh) const;

    FakeRendererContext context;
    CoreMaterials materials;
    std::unique_ptr<reality::renderer::SceneResources> resources;
    std::unique_ptr<reality::renderer::GpuScene> gpuScene;
    std::unique_ptr<reality::renderer::CpuCulling> culling;
    reality::renderer::CullingView view; // LOD 0 of everything.
    reality::renderer::SceneProxy scene;
    reality::renderer::RelativeScene relative;

    FakeAssetSource source;
    reality::core::ThreadPool workers{1};
    reality::core::AssetLoader loader{source, workers};
    std::uint64_t nextObjectId = 1;

    reality::core::AssetId box;
    reality::core::AssetId ball;
    reality::core::AssetId opaque;
    reality::core::AssetId masked;
    reality::core::AssetId twoSided;
    reality::core::AssetId blend;
};
