#include "GpuSceneFixture.h"

#include <doctest/doctest.h>

using namespace reality;
using namespace reality::renderer;
using core::AssetId;

GpuSceneFixture::GpuSceneFixture()
    : resources(SceneResources::Create(context.Get(), materials.registry, *materials.programs, materials.generated))
    , gpuScene(GpuScene::Create(context.Get()))
    , culling(CpuCulling::Create(context.Get()))
{
    REQUIRE(resources);
    REQUIRE(gpuScene);
    REQUIRE(culling);
    CameraProxy& camera = scene.camera.emplace();
    camera.projection = glm::mat4(0.0f);
    camera.projection[0][0] = camera.projection[1][1] = 1.0f;
    camera.projection[2][3] = -1.0f;
    camera.projection[3][2] = 0.1f;
    camera.extent = {64, 64};
    view.viewProjection = camera.projection;
    view.forcedLod = 0;

    box = AddMesh("Box");
    ball = AddMesh("Ball");
    opaque = AddMaterial("Opaque", MaterialBuilder());
    masked = AddMaterial("Masked", MaterialBuilder().Blend(core::MaterialBlendMode::Masked));
    twoSided = AddMaterial("TwoSided", MaterialBuilder().TwoSided());
    blend = AddMaterial("Blend", MaterialBuilder().Blend(core::MaterialBlendMode::Blend));
}

AssetId GpuSceneFixture::AddMesh(const std::string& name, const TestMesh& mesh)
{
    const AssetId id = source.Add({name + ".rmesh", core::AssetType::Mesh, mesh.Build(), 0, {}});
    const auto handle = loader.Load<core::MeshView>(id);
    loader.Wait(handle);
    REQUIRE(handle.Get() != nullptr);
    scene.assets.loadedMeshes.push_back(handle);
    return id;
}

AssetId GpuSceneFixture::AddMaterial(const std::string& name, const MaterialBuilder& material)
{
    const AssetId id = source.Add({name + ".rmat", core::AssetType::Material, material.Build(), 0, {}});
    const auto handle = loader.Load<core::MaterialView>(id);
    loader.Wait(handle);
    REQUIRE(handle.Get() != nullptr);
    scene.assets.loadedMaterials.push_back(handle);
    return id;
}

MeshProxy& GpuSceneFixture::Add(AssetId mesh, AssetId first, AssetId second, const glm::dvec3& position)
{
    MeshProxy& proxy = scene.meshes.emplace_back();
    proxy.world.m_position = position;
    proxy.localBounds = core::Aabb(glm::vec3(-0.5f), glm::vec3(0.5f));
    proxy.mesh = mesh;
    proxy.firstMaterial = static_cast<std::uint32_t>(scene.materials.size());
    proxy.materialCount = 2;
    proxy.objectId = nextObjectId++;
    scene.materials.push_back(first);
    scene.materials.push_back(second);
    return proxy;
}

void GpuSceneFixture::Update()
{
    Update(view);
}

void GpuSceneFixture::Update(const CullingView& usedView)
{
    const SceneAssetUpdates& assets = scene.assets;
    if (!assets.loadedMeshes.empty() || !assets.loadedMaterials.empty() || !assets.releasedMeshes.empty()
        || !assets.releasedMaterials.empty())
    {
        REQUIRE(resources->Apply(assets));
        resources->FinishReplacements();
        scene.assets.Clear();
        gpuScene->Invalidate();
    }
    REQUIRE(relative.Build(scene));
    gpuScene->Update(scene, relative, *resources, false);
    culling->Run(scene, *gpuScene, resources->GetMeshes(), usedView);
}

const GpuInstanceData& GpuSceneFixture::GetInstance(std::size_t proxy) const
{
    const std::uint32_t slot = gpuScene->GetProxySlots()[proxy];
    REQUIRE(slot < gpuScene->GetInstances().size());
    return gpuScene->GetInstances()[slot];
}

std::vector<GpuSceneFixture::Draw> GpuSceneFixture::GetDraws() const
{
    std::vector<Draw> draws;
    const DrawBatches& batches = gpuScene->GetBatches();
    constexpr auto kFirstBucket = static_cast<std::uint32_t>(CoreMaterials::kCorePbr) * MeshPipelineVariant::kCount;
    for (std::uint32_t bucket = 0; bucket < batches.GetBucketRanges().size(); ++bucket)
    {
        const DrawBatches::Range& range = batches.GetBucketRanges()[bucket];
        REQUIRE((range.count == 0 || bucket >= kFirstBucket));
        const std::uint32_t variant = bucket % MeshPipelineVariant::kCount;
        for (const auto& command : culling->GetCommands().subspan(range.first, range.count))
        {
            for (const VisibleDraw& visible :
                 culling->GetVisibleDraws().subspan(command.startInstanceLocation, command.instanceCount))
            {
                draws.push_back(
                    {variant, command.startIndexLocation, visible.instance, visible.material, visible.lod});
            }
        }
    }
    return draws;
}

std::uint32_t GpuSceneFixture::IndexOf(AssetId material) const
{
    return resources->GetMaterials().Find(material).block;
}

const GpuMesh& GpuSceneFixture::GetMesh(AssetId mesh) const
{
    const GpuMesh* const found = resources->GetMeshes().Find(mesh);
    REQUIRE(found != nullptr);
    return *found;
}
