#include "MaterialProject.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Thumbnails/AssetThumbnails.h>
#include <RealityEditor/Thumbnails/ThumbnailDiskCache.h>
#include <RealityEditor/Thumbnails/ThumbnailKey.h>
#include <RealityEngine/Application/OffscreenImageExchange.h>
#include <RealityEngine/ImGui/ImGuiImages.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>

#include <doctest/doctest.h>

#include <chrono>
#include <thread>

using namespace reality;
using namespace reality::editor;

namespace
{

std::optional<ThumbnailDiskCache::Result> Await(ThumbnailDiskCache& cache)
{
    for (int i = 0; i < 2000; ++i)
    {
        if (auto result = cache.TakeResult())
        {
            return result;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return std::nullopt;
}

ThumbnailImage MakeImage()
{
    return {2, 1, std::vector<std::byte>(8, std::byte{7})};
}

AssetCatalogEntry MakeEntry(std::uint64_t hash)
{
    AssetCatalogEntry entry;
    entry.m_id = core::AssetId::FromPath("Materials/Paint.rmat");
    entry.m_type = core::AssetType::Material;
    entry.m_cookedHash = hash;
    return entry;
}

} // namespace

TEST_CASE("Thumbnails: the disk cache gives back what was written, and nothing that is damaged")
{
    const ScopedTempDirectory directory;
    core::ThreadPool workers(2);
    const ThumbnailKey key{42};
    {
        ThumbnailDiskCache cache(directory.GetPath(), false, workers);
        cache.Write(key, MakeImage());
    } // Waits for the write.
    const auto file = directory.GetPath() / "000000000000002a.rthumb";
    REQUIRE(std::filesystem::exists(file));
    ThumbnailDiskCache cache(directory.GetPath(), true, workers);
    cache.Read(key);
    auto result = Await(cache);
    REQUIRE(result);
    REQUIRE(result->m_image);
    CHECK(result->m_image->m_width == 2);
    CHECK(result->m_image->m_pixels == MakeImage().m_pixels);

    auto bytes = *core::FileSystem::ReadBinary(file);
    bytes.back() = std::byte{8};
    REQUIRE(core::FileSystem::WriteBinary(file, bytes));
    cache.Read(key);
    result = Await(cache);
    REQUIRE(result);
    CHECK_FALSE(result->m_image);
}

TEST_CASE("Thumbnails: the key is of the content and of the stage")
{
    CHECK(ThumbnailKey::Make(MakeEntry(0)).m_value == 0);
    const ThumbnailKey key = ThumbnailKey::Make(MakeEntry(1));
    CHECK(key == ThumbnailKey::Make(MakeEntry(1)));
    CHECK_FALSE(key == ThumbnailKey::Make(MakeEntry(2)));
    core::CVarRegistry& registry = core::CVarRegistry::Get();
    REQUIRE(registry.SetFromText("sys.Editor.Thumbnails.Size", "128", core::CVarLayer::Runtime)
            == core::CVarSetResult::Applied);
    registry.DispatchChanges();
    CHECK_FALSE(key == ThumbnailKey::Make(MakeEntry(1)));
    static_cast<void>(registry.Clear("sys.Editor.Thumbnails.Size", core::CVarLayer::Runtime));
    registry.DispatchChanges();
    CHECK(key == ThumbnailKey::Make(MakeEntry(1)));
}

// The second run of the editor: everything comes from the disk, and nothing is asked to be drawn.
TEST_CASE("Thumbnails: what is on the disk is shown without drawing it")
{
    const ScopedTempDirectory directory;
    core::ThreadPool workers(2);
    const AssetCatalogEntry entry = MakeEntry(1);
    {
        ThumbnailDiskCache cache(directory.GetPath(), false, workers);
        cache.Write(ThumbnailKey::Make(entry), MakeImage());
    }
    engine::ImGuiImages images;
    engine::OffscreenImageExchange results;
    AssetThumbnails thumbnails(
        {.images = images, .results = results, .workers = workers, .directory = directory.GetPath()});
    thumbnails.Update();
    ThumbnailView view = thumbnails.Get(entry);
    CHECK(view.m_image == renderer::ImGuiTextureId::Invalid);
    CHECK(thumbnails.IsBusy());
    for (int i = 0; i < 2000 && view.m_image == renderer::ImGuiTextureId::Invalid; ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        thumbnails.Update();
        view = thumbnails.Get(entry);
    }
    REQUIRE(view.m_image != renderer::ImGuiTextureId::Invalid);
    CHECK(view.m_aspect == 2.0f);
    CHECK_FALSE(view.m_isStale);
    CHECK_FALSE(thumbnails.IsBusy());

    // Changed: the image before it stays until there is another one.
    const ThumbnailView stale = thumbnails.Get(MakeEntry(2));
    CHECK(stale.m_image == view.m_image);
    CHECK(stale.m_isStale);
}

TEST_CASE("Thumbnails: the hash of a cooked asset follows that of its dependencies")
{
    MaterialProject project;
    core::ThreadPool workers(2);
    AssetCatalog catalog(project.CatalogDesc(), workers);
    catalog.Wait();
    const auto hashOf = [&catalog](std::string_view path) { return FindAsset(catalog, path).m_cookedHash; };
    const std::uint64_t paint = hashOf("Materials/Paint.rmat");
    const std::uint64_t blue = hashOf("Materials/Blue.rmat");
    const std::uint64_t checker = hashOf("Textures/Checker.dds");
    CHECK(paint != 0);
    CHECK(checker != 0);
    project.Write("Materials/Paint.rmaterial", R"({
    "shader": "Core_PBR",
    "parameters": { "RoughnessFactor": 0.9 },
    "textures": { "BaseColorTexture": "Textures/Checker.dds" }
})");
    project.Cook();
    catalog.Refresh();
    catalog.Wait();
    CHECK(hashOf("Materials/Paint.rmat") != paint);
    CHECK(hashOf("Materials/Blue.rmat") != blue); // Its parent is a dependency.
    CHECK(hashOf("Textures/Checker.dds") == checker);
}
