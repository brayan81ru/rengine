#include <RealityEngine/RenderBridge/MaterialParameters.h>
#include <RealityEngine/RenderBridge/RenderAssets.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>

#include "SceneFixture.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <string>
#include <thread>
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
            && updates.loadedMaterials.empty() && updates.loadedMeshes.empty()
            && updates.materialParameters.empty();
    }

    AssetId AddMaterial(const char* path, AssetId parent = {}, AssetId usedTexture = {})
    {
        TestMaterial description;
        description.parent = parent;
        description.textures.resize(usedTexture.m_value != 0 ? 1 : 0);
        for (MaterialTexture& reference : description.textures)
        {
            reference.m_texture = usedTexture;
        }
        return source.Add({path, AssetType::Material, description.Build(), 0, {}});
    }

    // Frames that use the material until it can be used.
    void Load(AssetId id)
    {
        for (int frame = 0; frame < 10000 && assets.UseMaterial(id) != id; ++frame)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            Frame();
        }
        REQUIRE(assets.UseMaterial(id) == id);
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

TEST_CASE("RenderAssets: a master is announced before its instance and released after it")
{
    ScopedRetainedFrames retained(2);
    AssetsFixture f;
    const AssetId textures[] = {f.texture,
                                f.source.Add({"Own.dds", AssetType::Texture, TestTexture::Sample(), 0, {}})};
    const AssetId master = f.AddMaterial("Master.rmat", {}, textures[0]);
    const AssetId instance = f.AddMaterial("Instance.rmat", master, textures[1]);
    f.Frame();
    CHECK(f.assets.UseMaterial(instance).m_value == 0);
    {
        const auto file = f.Wait<MaterialView>(instance);

        SUBCASE("together, although the instance was used first")
        {
            const auto masterFile = f.Wait<MaterialView>(master);
            const auto first = f.Wait<TextureView>(textures[0]);
            const auto second = f.Wait<TextureView>(textures[1]);
            f.Frame();
            REQUIRE(f.updates.loadedMaterials.size() == 2);
            CHECK(f.updates.loadedMaterials[0].GetId() == master);
            CHECK(f.updates.loadedMaterials[1].GetId() == instance);
            CHECK(f.updates.loadedTextures.size() == 2);
        }
        SUBCASE("before: the texture of the instance is still loading")
        {
            const auto masterFile = f.Wait<MaterialView>(master);
            const auto first = f.Wait<TextureView>(textures[0]);
            f.source.CloseGate();
            f.Frame();
            REQUIRE(f.updates.loadedMaterials.size() == 1);
            CHECK(f.updates.loadedMaterials[0].GetId() == master);
            CHECK(f.assets.UseMaterial(instance).m_value == 0);
            f.source.OpenGate();
            f.Load(instance);
        }
        SUBCASE("before: the master is still loading")
        {
            f.source.CloseGate();
            f.Frame();
            CHECK(f.updates.loadedMaterials.empty());
            CHECK(f.assets.UseMaterial(instance).m_value == 0);
            f.source.OpenGate();
            f.Load(instance);
        }
    }

    // The master stays while only the instance is used, and the other way round too.
    for (int frame = 0; frame < 5; ++frame)
    {
        CHECK(f.assets.UseMaterial(instance) == instance);
        f.Frame();
        CHECK(f.IsEmpty());
    }
    f.Frame();
    CHECK(f.IsEmpty());
    f.Frame();
    REQUIRE(f.updates.releasedMaterials.size() == 2);
    CHECK(f.updates.releasedMaterials[0] == instance);
    CHECK(f.updates.releasedMaterials[1] == master);
    CHECK(f.updates.releasedTextures.size() == 2);

    // Again, now with the master in use before and after.
    f.Load(master);
    f.Load(instance);
    f.Frame();
    f.assets.UseMaterial(master);
    f.Frame();
    f.assets.UseMaterial(master);
    f.Frame();
    REQUIRE(f.updates.releasedMaterials.size() == 1);
    CHECK(f.updates.releasedMaterials[0] == instance);
    CHECK(f.updates.releasedTextures.size() == 1);
    CHECK(f.assets.UseMaterial(master) == master);
    CHECK(f.log->m_entries.empty());
}

TEST_CASE("RenderAssets: an instance fails, with an error, if its parent is not a master that can be loaded")
{
    AssetsFixture f;
    const char* reason = "";
    AssetId broken;
    std::size_t errors = 1;
    SUBCASE("itself")
    {
        broken = f.AddMaterial("Self.rmat", AssetId::FromPath("Self.rmat"));
        reason = "its own parent";
    }
    SUBCASE("another instance")
    {
        const AssetId middle = f.AddMaterial("Middle.rmat", f.AddMaterial("Master.rmat"));
        broken = f.AddMaterial("Leaf.rmat", middle);
        reason = "another instance";
    }
    SUBCASE("a cycle")
    {
        f.AddMaterial("A.rmat", AssetId::FromPath("B.rmat"));
        broken = f.AddMaterial("B.rmat", AssetId::FromPath("A.rmat"));
        reason = "another instance";
        errors = 2;
    }
    SUBCASE("missing")
    {
        broken = f.AddMaterial("Orphan.rmat", AssetId::FromPath("Missing.rmat"));
        reason = "could not be loaded";
        errors = 2; // The one of AssetLoader too.
    }
    SUBCASE("of another type")
    {
        broken = f.AddMaterial("Mesh.rmat", f.mesh);
        reason = "could not be loaded";
        errors = 2;
    }
    const auto hasFailed = [&] {
        return std::ranges::any_of(f.log->m_entries, [&](const MemoryLogSink::Entry& entry) {
            return entry.m_level == LogLevel::Error && entry.m_message.find(reason) != std::string::npos;
        });
    };
    for (int frame = 0; frame < 10000 && !hasFailed(); ++frame)
    {
        f.Frame();
        CHECK(f.assets.UseMaterial(broken).m_value == 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(hasFailed());
    for (int frame = 0; frame < 20; ++frame)
    {
        f.Frame();
        CHECK(f.assets.UseMaterial(broken).m_value == 0);
        CHECK(std::ranges::none_of(f.updates.loadedMaterials,
                                   [&](const auto& material) { return material.GetId() == broken; }));
    }
    CHECK(f.log->m_entries.size() == errors);
    CHECK(f.source.GetReadCount(broken) == 1);
}

TEST_CASE("RenderAssets: the changes of a material are sent once, when it is loaded, and again if it is loaded again")
{
    ScopedRetainedFrames retained(2);
    AssetsFixture f;
    const AssetId material = f.AddMaterial("Lamp.rmat");
    MaterialParameters& parameters = f.assets.GetMaterialParameters();
    parameters.Set(material, "EmissiveFactor", glm::vec3(1.0f, 2.0f, 3.0f));
    parameters.Set(material, "RoughnessFactor", 0.5f);
    parameters.Set(material, "MetallicFactor", 0.5f);
    parameters.Reset(material, "MetallicFactor");
    f.Frame();
    CHECK(f.IsEmpty()); // Nor does it load it.
    CHECK(f.source.GetReadCount() == 0);

    f.Load(material);
    REQUIRE(f.updates.loadedMaterials.size() == 1);
    REQUIRE(f.updates.materialParameters.size() == 2);
    CHECK(f.updates.materialParameters[0].material == material);
    CHECK(f.updates.materialParameters[0].name == "EmissiveFactor");
    CHECK(f.updates.materialParameters[0].type == MaterialParameterType::Float3);
    CHECK(f.updates.materialParameters[0].value == std::array<float, 4>{1.0f, 2.0f, 3.0f, 0.0f});
    CHECK_FALSE(f.updates.materialParameters[0].isReset);
    CHECK(f.updates.materialParameters[1].name == "RoughnessFactor");

    parameters.Set(material, "RoughnessFactor", 0.5f); // The same.
    f.Frame();
    CHECK(f.IsEmpty());
    f.assets.UseMaterial(material);
    parameters.Set(material, "RoughnessFactor", 0.25f);
    parameters.Set(material, "RoughnessFactor", 0.75f);
    f.Frame();
    REQUIRE(f.updates.materialParameters.size() == 1);
    CHECK(f.updates.materialParameters[0].value[0] == 0.75f);

    f.Frame();
    f.Frame();
    REQUIRE(f.updates.releasedMaterials.size() == 1);
    CHECK(f.updates.materialParameters.empty());
    f.Load(material);
    CHECK(f.updates.materialParameters.size() == 2);

    parameters.Reset(material);
    f.Frame();
    REQUIRE(f.updates.materialParameters.size() == 2);
    CHECK(f.updates.materialParameters[0].isReset);
    CHECK(f.updates.materialParameters[1].isReset);
    parameters.Reset(material);
    f.assets.UseMaterial(material);
    f.Frame();
    CHECK(f.IsEmpty());
}

TEST_CASE("RenderAssets: a frame announces no more than its upload budget, and says what is left")
{
    CVarRegistry::Get().Set("r.Loading.UploadBudgetMB", CVarValue{std::int32_t{0}}, CVarLayer::Runtime); // One in each frame.
    AssetsFixture f;
    f.Frame();
    f.assets.UseMesh(f.mesh);
    f.assets.UseTexture(f.texture);
    CHECK(f.assets.GetProgress().m_total == 2);
    CHECK(f.assets.GetProgress().m_pending == 2);
    f.Wait<MeshView>(f.mesh);
    f.Wait<TextureView>(f.texture);

    f.Frame();
    CHECK(f.updates.loadedTextures.size() + f.updates.loadedMeshes.size() == 1);
    CHECK(f.assets.GetProgress().m_pending == 1);
    f.Frame();
    CHECK(f.updates.loadedTextures.size() + f.updates.loadedMeshes.size() == 1);
    CHECK(f.assets.GetProgress().m_pending == 0);
    CVarRegistry::Get().Clear("r.Loading.UploadBudgetMB", CVarLayer::Runtime);
}

namespace
{

// The assets of AssetsFixture, cooked again: the same paths, in another source with its loader.
struct Recooked
{
    FakeAssetSource source;
    std::shared_ptr<ThreadPool> workers = std::make_shared<ThreadPool>(1);
    AssetLoader loader{source, *workers};

    void Add(const char* path, AssetType type, std::vector<std::byte> bytes)
    {
        source.Add({path, type, std::move(bytes), 0, {}});
    }
};

std::vector<std::byte> MaterialBytes(AssetId parent, AssetId usedTexture)
{
    TestMaterial description;
    description.parent = parent;
    description.textures.resize(usedTexture.m_value != 0 ? 1 : 0);
    for (MaterialTexture& reference : description.textures)
    {
        reference.m_texture = usedTexture;
    }
    return description.Build();
}

// Frames that use what is given until something is released. Until then, everything keeps being usable.
template <class Use>
void FramesUntilSwap(AssetsFixture& f, const Use& use)
{
    for (int frame = 0; frame < 10000; ++frame)
    {
        use();
        f.Frame();
        if (!f.IsEmpty())
        {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    FAIL("nothing was swapped");
}

} // namespace

TEST_CASE("RenderAssets: a reload reads and swaps only what changed, in one frame and without a frame without it")
{
    Recooked cooked; // Outlives the assets that load from it.
    AssetsFixture f;
    const AssetId master = f.AddMaterial("Master.rmat", {}, f.texture);
    const AssetId instance = f.AddMaterial("Instance.rmat", master);
    f.Load(instance);
    f.assets.UseMesh(f.mesh);
    f.Wait<MeshView>(f.mesh);
    f.Frame();
    REQUIRE(f.assets.UseMesh(f.mesh) != nullptr);
    f.updates.Clear();

    cooked.Add("Box.rmesh", AssetType::Mesh, TestMesh().Build());
    cooked.Add("Master.rmat", AssetType::Material, MaterialBytes({}, f.texture));
    cooked.Add("Instance.rmat", AssetType::Material, MaterialBytes(master, {}));
    cooked.Add("Props/Box/Wood.dds", AssetType::Texture, TestTexture::Sample());
    std::vector<AssetId> changed;
    const auto use = [&] {
        CHECK(f.assets.UseMesh(f.mesh) != nullptr);
        CHECK(f.assets.UseMaterial(instance) == instance);
    };

    SUBCASE("a texture: its materials are announced again, the master first")
    {
        changed = {f.texture};
        cooked.source.CloseGate();
        f.assets.Reload(cooked.loader, changed);
        for (int frame = 0; frame < 3; ++frame)
        {
            use();
            f.Frame();
            CHECK(f.IsEmpty());
        }
        CHECK(f.assets.GetProgress().m_pending == 1);
        cooked.source.OpenGate();
        FramesUntilSwap(f, use);
        REQUIRE(f.updates.releasedTextures.size() == 1);
        REQUIRE(f.updates.loadedTextures.size() == 1);
        CHECK(f.updates.releasedTextures[0] == f.texture);
        CHECK(f.updates.loadedTextures[0].GetId() == f.texture);
    }
    SUBCASE("a master")
    {
        changed = {master};
        f.assets.Reload(cooked.loader, changed);
        FramesUntilSwap(f, use);
        CHECK(f.updates.loadedTextures.empty());
    }
    REQUIRE(f.updates.releasedMaterials.size() == 2);
    CHECK(f.updates.releasedMaterials[0] == instance);
    CHECK(f.updates.releasedMaterials[1] == master);
    REQUIRE(f.updates.loadedMaterials.size() == 2);
    CHECK(f.updates.loadedMaterials[0].GetId() == master);
    CHECK(f.updates.loadedMaterials[1].GetId() == instance);
    CHECK(f.updates.releasedMeshes.empty());
    CHECK(f.updates.loadedMeshes.empty());
    CHECK(cooked.source.GetReadCount() == 1);
    use();
    f.Frame();
    CHECK(f.IsEmpty());
}

TEST_CASE("RenderAssets: a draft takes the place of a material until it is cleared")
{
    AssetsFixture f;
    const AssetId material = f.AddMaterial("Draft.rmat");
    const std::vector<std::byte> draft = MaterialBytes({}, f.texture);

    CHECK_FALSE(f.assets.SetMaterialDraft(material, std::span(draft).first(8)));
    f.Load(material);
    f.updates.Clear();
    REQUIRE(f.assets.SetMaterialDraft(material, draft));
    const auto use = [&] { CHECK(f.assets.UseMaterial(material) == material); };
    FramesUntilSwap(f, use);
    while (f.updates.releasedMaterials.empty()) // The texture of the draft comes first.
    {
        FramesUntilSwap(f, use);
    }
    REQUIRE(f.updates.loadedMaterials.size() == 1);
    REQUIRE(f.updates.loadedMaterials[0].Get()->GetTextures().size() == 1);
    CHECK(f.updates.releasedMaterials[0] == material);

    f.assets.ClearMaterialDraft(material);
    FramesUntilSwap(f, use);
    REQUIRE(f.updates.loadedMaterials.size() == 1);
    CHECK(f.updates.loadedMaterials[0].Get()->GetTextures().empty());
}
