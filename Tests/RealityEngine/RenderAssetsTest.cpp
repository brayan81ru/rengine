#include <RealityEngine/RenderBridge/RenderAssets.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>

#include "SceneFixture.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace reality::core;
using namespace reality::engine;
using reality::renderer::SceneAssetUpdates;

namespace
{

struct AssetsFixture : SceneFixture
{
    RenderAssets assets{loader};
    SceneAssetUpdates updates;

    void Frame()
    {
        updates.Clear();
        assets.Update(updates);
    }

    bool IsEmpty() const
    {
        return updates.releasedMeshes.empty() && updates.releasedMaterials.empty()
            && updates.releasedTextures.empty() && updates.loadedTextures.empty()
            && updates.loadedMaterials.empty() && updates.loadedMeshes.empty();
    }
};

} // namespace

TEST_CASE("RenderAssets: a mesh is announced once, with what the scene needs of it")
{
    AssetsFixture f;
    f.Frame();
    CHECK(f.assets.UseMesh(f.mesh) == nullptr);
    CHECK(f.assets.UseMesh(f.mesh) == nullptr);
    f.Wait<MeshView>(f.mesh);
    CHECK(f.assets.UseMesh(f.mesh) == nullptr); // Not until the next Update.

    f.Frame();
    REQUIRE(f.updates.loadedMeshes.size() == 1);
    CHECK(f.updates.loadedMeshes[0].GetId() == f.mesh);
    CHECK(f.updates.loadedMeshes[0].Get() != nullptr);
    const RenderMeshInfo* const info = f.assets.UseMesh(f.mesh);
    REQUIRE(info != nullptr);
    CHECK(info->bounds.GetMin() == glm::vec3(0.0f));
    CHECK(info->bounds.GetMax() == glm::vec3(1.0f, 1.0f, 0.0f));
    REQUIRE(info->materials.size() == 2);
    CHECK(info->materials[0] == f.material);
    CHECK(info->materials[1].m_value == 0);

    f.Frame();
    CHECK(f.IsEmpty());
    CHECK(f.assets.UseMesh(f.mesh) != nullptr);
}

TEST_CASE("RenderAssets: a material is announced with its textures or after them")
{
    AssetsFixture f;
    f.Frame();
    CHECK(f.assets.UseMaterial(f.material).m_value == 0);
    const AssetHandle<MaterialView> material = f.Wait<MaterialView>(f.material);

    SUBCASE("after: the texture is still loading")
    {
        f.source.CloseGate();
        f.Frame();
        CHECK(f.IsEmpty());
        CHECK(f.assets.UseMaterial(f.material).m_value == 0);
        f.Frame();
        CHECK(f.IsEmpty());
        f.source.OpenGate();
        f.Wait<TextureView>(f.texture);
        f.Frame();
    }
    SUBCASE("together: the texture was ready")
    {
        const AssetHandle<TextureView> texture = f.Wait<TextureView>(f.texture);
        f.Frame();
    }
    REQUIRE(f.updates.loadedTextures.size() == 1);
    CHECK(f.updates.loadedTextures[0].GetId() == f.texture);
    REQUIRE(f.updates.loadedMaterials.size() == 1);
    CHECK(f.updates.loadedMaterials[0].GetId() == f.material);
    CHECK(f.assets.UseMaterial(f.material) == f.material);
    CHECK(f.assets.UseMaterial(AssetId{}).m_value == 0);
}

TEST_CASE("RenderAssets: a texture without material is announced once, and released when not used")
{
    ScopedRetainedFrames retained(2);
    AssetsFixture f;
    f.Frame();
    CHECK(f.assets.UseTexture(AssetId{}).m_value == 0);
    CHECK(f.assets.UseTexture(f.texture).m_value == 0);
    f.Wait<TextureView>(f.texture);
    CHECK(f.assets.UseTexture(f.texture).m_value == 0); // Not until the next Update.

    f.Frame();
    REQUIRE(f.updates.loadedTextures.size() == 1);
    CHECK(f.updates.loadedTextures[0].GetId() == f.texture);
    CHECK(f.assets.UseTexture(f.texture) == f.texture);

    f.Frame();
    CHECK(f.IsEmpty());
    f.Frame();
    CHECK(f.IsEmpty());
    f.Frame();
    REQUIRE(f.updates.releasedTextures.size() == 1);
    CHECK(f.updates.releasedTextures[0] == f.texture);
}

TEST_CASE("RenderAssets: a material whose texture fails is announced without it")
{
    AssetsFixture f;
    TestMaterial description;
    description.textures.resize(1);
    description.textures[0].m_texture = AssetId::FromPath("Missing.dds");
    const AssetId broken = f.source.Add({"Broken.rmat", AssetType::Material, description.Build(), 0, {}});
    f.Frame();
    f.assets.UseMaterial(broken);
    f.Wait<MaterialView>(broken);
    f.Frame();
    f.assets.UseMaterial(broken);
    f.Frame();
    f.assets.UseMaterial(broken);
    CHECK(f.assets.UseMaterial(broken) == broken);
}

TEST_CASE("RenderAssets: what fails is not announced, not tried again while in use, and not released")
{
    ScopedRetainedFrames retained(2);
    AssetsFixture f;
    std::vector<std::byte> bytes = TestMesh().Build();
    bytes.back() ^= std::byte{1};
    const AssetId corrupt = f.source.Add({"Bad.rmesh", AssetType::Mesh, bytes, 0, {}});
    const AssetId missing = AssetId::FromPath("Missing.rmat");
    for (int frame = 0; frame < 8; ++frame)
    {
        f.Frame();
        CHECK(f.IsEmpty());
        CHECK(f.assets.UseMesh(corrupt) == nullptr);
        CHECK(f.assets.UseMaterial(missing).m_value == 0);
        if (frame == 0)
        {
            f.Wait<MeshView>(corrupt);
        }
    }
    // One read, shared with the handle of the test, and one error for each of the two.
    CHECK(f.source.GetReadCount(corrupt) == 1);
    CHECK(f.log->m_entries.size() == 2);
    for (int frame = 0; frame < 4; ++frame)
    {
        f.Frame();
        CHECK(f.IsEmpty());
    }
}

TEST_CASE("RenderAssets: released after the retained frames, only what was announced, and loaded again")
{
    ScopedRetainedFrames retained(3);
    AssetsFixture f;
    f.Frame();
    f.assets.UseMesh(f.mesh);
    f.assets.UseMaterial(f.material);
    f.Wait<MeshView>(f.mesh);
    f.Wait<MaterialView>(f.material);
    {
        const AssetHandle<TextureView> texture = f.Wait<TextureView>(f.texture);
        f.Frame();
    }
    REQUIRE(f.updates.loadedMeshes.size() == 1);
    REQUIRE(f.updates.loadedMaterials.size() == 1);
    REQUIRE(f.updates.loadedTextures.size() == 1);
    f.assets.UseMesh(f.mesh);
    f.assets.UseMaterial(f.material);

    // Three frames without use. A use within them keeps it.
    for (int frame = 0; frame < 3; ++frame)
    {
        f.Frame();
        CHECK(f.IsEmpty());
    }
    f.assets.UseMesh(f.mesh);
    f.Frame();
    REQUIRE(f.updates.releasedMaterials.size() == 1);
    REQUIRE(f.updates.releasedTextures.size() == 1);
    CHECK(f.updates.releasedMaterials[0] == f.material);
    CHECK(f.updates.releasedTextures[0] == f.texture);
    CHECK(f.updates.releasedMeshes.empty());
    f.Frame();
    f.Frame();
    CHECK(f.IsEmpty());
    f.Frame();
    REQUIRE(f.updates.releasedMeshes.size() == 1);
    CHECK(f.updates.releasedMeshes[0] == f.mesh);

    const std::size_t reads = f.source.GetReadCount(f.mesh);
    CHECK(f.assets.UseMesh(f.mesh) == nullptr);
    f.updates.Clear(); // Drops the handles that the renderer would have consumed.
    f.Wait<MeshView>(f.mesh);
    f.Frame();
    CHECK(f.updates.loadedMeshes.size() == 1);
    CHECK(f.assets.UseMesh(f.mesh) != nullptr);
    CHECK(f.source.GetReadCount(f.mesh) == reads + 1);
}

TEST_CASE("RenderAssets: what is released before it finishes loading is not announced as released")
{
    ScopedRetainedFrames retained(0); // At least 1.
    AssetsFixture f;
    f.source.CloseGate();
    f.Frame();
    f.assets.UseMesh(f.mesh);
    f.Frame();
    f.assets.UseMesh(f.mesh);
    f.Frame();
    CHECK(f.IsEmpty());
    f.Frame();
    CHECK(f.IsEmpty());
    f.source.OpenGate();
}
