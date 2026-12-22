// What the cooker writes, loaded by the runtime of RealityCore.
#include "CookFixture.h"
#include "TestImages.h"
#include "TextureModels.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <ostream> // doctest prints string_view.
#include <string>
#include <vector>

using namespace reality::core;

namespace
{

// A model with an embedded image, used as color and as normals, and a loose one.
void CookHero(CookFixture& fixture)
{
    const std::vector<std::byte> png = TestImages::Png(TestImages::Gradient(16, 16), 16, 16, 4);
    fixture.Write("Props/orm.png", png);
    fixture.Write("Props/Hero.glb",
                  TextureModels::Glb("[{\"bufferView\":3,\"mimeType\":\"image/png\",\"name\":\"Skin\"},"
                                     "{\"uri\":\"orm.png\"}]",
                                     2,
                                     "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},"
                                     "\"metallicRoughnessTexture\":{\"index\":1}},"
                                     "\"normalTexture\":{\"index\":0}",
                                     png));
    const bool cooked = fixture.Cook();
    INFO(fixture.GetErrors());
    REQUIRE(cooked);
}

std::unique_ptr<LooseAssetSource> OpenSource(const CookFixture& fixture)
{
    AssetLoadError error = AssetLoadError::None;
    auto source = LooseAssetSource::Open(fixture.GetOutput(), error);
    REQUIRE(source != nullptr);
    return source;
}

// Changes a bit of a cooked file.
void Damage(const CookFixture& fixture, std::string_view path, std::size_t fromEnd = 1)
{
    const std::filesystem::path file = fixture.GetOutput() / Paths::FromUtf8(path).value();
    auto bytes = FileSystem::ReadBinary(file);
    REQUIRE(bytes);
    (*bytes)[bytes->size() - fromEnd] ^= std::byte{1};
    REQUIRE(FileSystem::WriteBinary(file, *bytes));
}

bool Contains(std::span<const AssetId> ids, AssetId id)
{
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

} // namespace

TEST_CASE("The runtime loads everything that the cooker writes, following the dependencies")
{
    CookFixture fixture;
    CookHero(fixture);
    const auto source = OpenSource(fixture);
    ThreadPool workers(2);
    AssetLoader loader(*source, workers);

    std::vector<AssetId> reached;
    std::vector<AssetHandle<MaterialView>> materials;
    std::size_t meshCount = 0;
    for (const ManifestEntry& entry : source->GetManifest().GetEntries())
    {
        if (entry.m_type != AssetType::Mesh)
        {
            continue;
        }
        ++meshCount;
        const AssetHandle<MeshView> mesh = loader.Load<MeshView>(entry.m_id);
        loader.Wait(mesh);
        REQUIRE(mesh.Get() != nullptr);
        reached.push_back(entry.m_id);
        CHECK(mesh.Get()->GetStreams(0).m_positions.size() == 3);
        const auto dependencies = source->GetManifest().GetDependencies(entry);
        for (const MeshMaterialSlot& slot : mesh.Get()->GetMaterialSlots())
        {
            CHECK(Contains(dependencies, slot.m_material));
            materials.push_back(loader.Load<MaterialView>(slot.m_material));
            reached.push_back(slot.m_material);
        }
    }
    CHECK(meshCount == 1);
    REQUIRE(materials.size() == 1);

    loader.Wait(materials.front());
    const MaterialView* const material = materials.front().Get();
    REQUIRE(material != nullptr);
    CHECK(material->GetShader() == CorePbrMaterial::kShader);
    const auto dependencies = source->Find(materials.front().GetId())->m_dependencies;
    CHECK(dependencies.size() == 3);

    const auto load = [&](std::string_view name, std::string_view path, DxgiFormat format) {
        CAPTURE(name);
        const MaterialTexture* const use = material->FindTexture(name);
        REQUIRE(use != nullptr);
        CHECK(use->m_texture == AssetId::FromPath(path));
        CHECK(Contains(dependencies, use->m_texture));
        const AssetHandle<TextureView> texture = loader.Load<TextureView>(use->m_texture);
        loader.Wait(texture);
        REQUIRE(texture.Get() != nullptr);
        CHECK(texture.Get()->GetFormat() == format);
        CHECK(texture.Get()->GetWidth() == 16);
        CHECK(texture.Get()->GetMipCount() == 5);
        CHECK(texture.Get()->GetSubresource(4).m_width == 1);
        reached.push_back(use->m_texture);
    };
    // The same image: sRGB as color, BC5 as normals.
    load(CorePbrMaterial::kBaseColorTexture, "Props/Hero/Skin.dds", DxgiFormat::Bc7UnormSrgb);
    load(CorePbrMaterial::kNormalTexture, "Props/Hero/Skin_normal.dds", DxgiFormat::Bc5Unorm);
    load(CorePbrMaterial::kMetallicRoughnessTexture, "Props/orm.dds", DxgiFormat::Bc7Unorm);

    CHECK(reached.size() == source->GetManifest().GetEntries().size());
    for (const ManifestEntry& entry : source->GetManifest().GetEntries())
    {
        CHECK(Contains(reached, entry.m_id));
    }
}

TEST_CASE("The runtime rejects a cooked file with a changed byte")
{
    CookFixture fixture;
    CookHero(fixture);
    Damage(fixture, "Props/Hero/Skin.dds"); // A texel.
    Damage(fixture, "Props/Hero.rmesh");
    {
        const auto source = OpenSource(fixture);
        ThreadPool workers(2);
        AssetLoader loader(*source, workers);
        const auto texture = loader.Load<TextureView>(AssetId::FromPath("Props/Hero/Skin.dds"));
        const auto mesh = loader.Load<MeshView>(AssetId::FromPath("Props/Hero.rmesh"));
        loader.Wait(texture);
        loader.Wait(mesh);
        CHECK(texture.GetError() == AssetLoadError::Corrupt);
        CHECK(mesh.GetError() == AssetLoadError::Corrupt);
    }

    Damage(fixture, "Assets.rmanifest");
    AssetLoadError error = AssetLoadError::None;
    CHECK(LooseAssetSource::Open(fixture.GetOutput(), error) == nullptr);
    CHECK(error == AssetLoadError::Corrupt);
}
