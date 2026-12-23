#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/RenderBridge/MaterialParameters.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityEngine/Scene/World.h>
#include <RealityRenderCore/RenderThread/ProxyBuffer.h>
#include <RealityRenderCore/RenderThread/RenderThread.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include "SceneFixture.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace reality::core;
using namespace reality::engine;
using namespace reality::renderer;
using reality::rendercore::ProxyBuffer;
using reality::rendercore::RenderFrame;
using reality::rendercore::RenderThread;

namespace
{

// What a renderer would have on the GPU, checking the rules of SceneAssetUpdates. Render Thread only.
struct RendererModel
{
    std::set<AssetId> meshes;
    std::set<AssetId> materials;
    std::set<AssetId> textures;
    std::map<AssetId, AssetId> masters; // Of the instances that are loaded.
    RelativeScene relative;
    std::size_t errors = 0;
    std::size_t releases = 0;
    std::size_t drawn = 0;
    std::size_t changes = 0;

    void Release(std::set<AssetId>& kept, const std::vector<AssetId>& released)
    {
        for (const AssetId id : released)
        {
            errors += kept.erase(id) == 1 ? 0 : 1;
            ++releases;
        }
    }

    void Apply(const SceneProxy& scene)
    {
        Release(meshes, scene.assets.releasedMeshes);
        for (const AssetId id : scene.assets.releasedMaterials)
        {
            masters.erase(id);
            errors += static_cast<std::size_t>(
                std::ranges::count_if(masters, [id](const auto& entry) { return entry.second == id; }));
        }
        Release(materials, scene.assets.releasedMaterials);
        Release(textures, scene.assets.releasedTextures);
        for (const auto& texture : scene.assets.loadedTextures)
        {
            errors += texture.Get() != nullptr && textures.insert(texture.GetId()).second ? 0 : 1;
        }
        for (const auto& material : scene.assets.loadedMaterials)
        {
            errors += material.Get() != nullptr && materials.insert(material.GetId()).second ? 0 : 1;
            if (material.Get() != nullptr && material.Get()->IsInstance())
            {
                errors += materials.contains(material.Get()->GetParent()) ? 0 : 1;
                masters[material.GetId()] = material.Get()->GetParent();
            }
        }
        for (const auto& mesh : scene.assets.loadedMeshes)
        {
            errors += mesh.Get() != nullptr && meshes.insert(mesh.GetId()).second ? 0 : 1;
        }
        // Every texture of the test exists, so a material never lacks one.
        for (const auto& material : scene.assets.loadedMaterials)
        {
            if (const MaterialView* const view = material.Get())
            {
                for (const MaterialTexture& texture : view->GetTextures())
                {
                    errors += textures.contains(texture.m_texture) ? 0 : 1;
                }
            }
        }
        for (const MaterialParameterChange& change : scene.assets.materialParameters)
        {
            errors += materials.contains(change.material) ? 0 : 1;
            ++changes;
        }
        for (const MeshProxy& mesh : scene.meshes)
        {
            errors += meshes.contains(mesh.mesh) ? 0 : 1;
            for (std::uint32_t slot = 0; slot < mesh.materialCount; ++slot)
            {
                const AssetId id = scene.materials[mesh.firstMaterial + slot];
                errors += id.m_value == 0 || materials.contains(id) ? 0 : 1;
            }
        }
        if (relative.Build(scene))
        {
            drawn += relative.GetMeshes().size();
        }
    }
};

} // namespace

TEST_CASE("SceneExtractor: stress through a ProxyBuffer and a RenderThread")
{
    ScopedRetainedFrames retained(3);
    SceneFixture f;

    // Several materials with their own textures, and meshes that use them.
    std::vector<AssetId> materials{f.material, f.other};
    std::vector<AssetId> meshes{f.mesh};
    for (int i = 0; i < 4; ++i)
    {
        const std::string number = std::to_string(i);
        TestMaterial material;
        material.textures.resize(1);
        material.textures[0].m_texture =
            f.source.Add({number + ".dds", AssetType::Texture, TestTexture::Sample(), 0, {}});
        materials.push_back(f.source.Add({number + ".rmat", AssetType::Material, material.Build(), 0, {}}));
        material.parent = materials.back();
        materials.push_back(f.source.Add({number + "Instance.rmat", AssetType::Material, material.Build(), 0, {}}));
        meshes.push_back(f.source.Add({number + ".rmesh", AssetType::Mesh, TestMesh().Build(), 0, {}}));
    }

    ProxyBuffer<SceneProxy> proxies; // Before the thread.
    RendererModel renderer;
    SceneExtractor extractor(f.loader);
    World world;
    const Entity camera = world.Create();
    REQUIRE(world.GetTransforms().Add(camera) == TransformResult::Success);
    world.GetRegistry().emplace<CameraComponent>(camera);

    std::mt19937 random(7);
    std::vector<Entity> entities;
    {
        RenderThread renderThread;
        for (int frameIndex = 0; frameIndex < 3000; ++frameIndex)
        {
            const RenderFrame frame = renderThread.BeginFrame();
            if (entities.size() < 24 && random() % 3 == 0)
            {
                const Entity entity = world.Create();
                REQUIRE(world.GetTransforms().Add(entity) == TransformResult::Success);
                MeshComponent& mesh = world.GetRegistry().emplace<MeshComponent>(entity);
                mesh.m_mesh = meshes[random() % meshes.size()];
                mesh.m_materials = {materials[random() % materials.size()], materials[random() % materials.size()]};
                entities.push_back(entity);
            }
            if (!entities.empty() && random() % 4 == 0)
            {
                const std::size_t index = random() % entities.size();
                world.Destroy(entities[index]);
                entities.erase(entities.begin() + static_cast<std::ptrdiff_t>(index));
            }
            if (!entities.empty() && random() % 5 == 0)
            {
                MeshComponent& mesh = world.GetRegistry().get<MeshComponent>(entities[random() % entities.size()]);
                mesh.m_isVisible = !mesh.m_isVisible;
            }
            extractor.GetMaterialParameters().Set(materials[random() % materials.size()], "RoughnessFactor",
                                                  static_cast<float>(frameIndex));
            world.GetTransforms().Update();
            const reality::rhi::Extent2D extent{random() % 16 == 0 ? 0u : 64u, 64u};
            extractor.Extract(world, camera, extent, proxies.Write(frame));
            renderThread.EndFrame([&proxies, &renderer, frame] { renderer.Apply(proxies.Read(frame)); });
        }
    }
    CHECK(renderer.errors == 0);
    CHECK(renderer.drawn > 0);
    CHECK(renderer.releases > 0);
    CHECK(renderer.changes > 0);
    CHECK(f.log->m_entries.empty());
}
