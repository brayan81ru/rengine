#include "ScopedTempDirectory.h"
#include "TestAssets.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.

#include <algorithm>
#include <array>
#include <cstdint>

using namespace reality::core;

namespace
{

// The sample assets, written as the cooker would.
struct Cooked
{
    ScopedTempDirectory directory;
    std::vector<TestManifest::Asset> assets = TestManifest::SampleAssets();

    Cooked()
    {
        for (const TestManifest::Asset& asset : assets)
        {
            Write(asset.path, asset.bytes);
        }
        Write(ManifestFormat::kFileName, TestManifest(assets).Build());
    }

    std::filesystem::path Path(std::string_view path) const
    {
        return directory.GetPath() / Paths::FromUtf8(path).value();
    }

    void Write(std::string_view path, std::span<const std::byte> data) const
    {
        REQUIRE(FileSystem::CreateDirectories(Path(path).parent_path()));
        REQUIRE(FileSystem::WriteBinary(Path(path), data));
    }
};

AssetLoadError OpenError(const std::filesystem::path& root)
{
    AssetLoadError error = AssetLoadError::None;
    const auto source = LooseAssetSource::Open(root, error);
    CHECK((source == nullptr) == (error != AssetLoadError::None));
    return error;
}

} // namespace

TEST_CASE("LooseAssetSource: finds and reads the assets of the manifest")
{
    const Cooked cooked;
    AssetLoadError error = AssetLoadError::Corrupt;
    const auto source = LooseAssetSource::Open(cooked.directory.GetPath(), error);
    REQUIRE(source != nullptr);
    CHECK(error == AssetLoadError::None);
    CHECK(source->GetManifest().GetEntries().size() == 3);

    const AssetId id = AssetId::FromPath("Props/Box.rmesh");
    const auto info = source->Find(id);
    REQUIRE(info);
    CHECK(info->m_type == AssetType::Mesh);
    CHECK(info->m_path == "Props/Box.rmesh");
    CHECK(info->m_fileSize == cooked.assets[0].bytes.size());
    REQUIRE(info->m_dependencies.size() == 1);
    CHECK_FALSE(source->Find(AssetId::FromPath("Props/Other.rmesh")));

    AssetBuffer file;
    REQUIRE(source->Read(id, file) == AssetLoadError::None);
    CHECK(std::ranges::equal(file.GetBytes(), cooked.assets[0].bytes));
    CHECK(source->Read(AssetId{1}, file) == AssetLoadError::NotFound);
}

TEST_CASE("LooseAssetSource: damaged and missing files")
{
    const Cooked cooked;
    AssetLoadError error = AssetLoadError::None;
    const auto source = LooseAssetSource::Open(cooked.directory.GetPath(), error);
    REQUIRE(source != nullptr);
    const AssetId mesh = AssetId::FromPath("Props/Box.rmesh");
    const AssetId texture = AssetId::FromPath("Props/Box/Wood.dds");
    AssetBuffer file;

    std::vector<std::byte> bytes = cooked.assets[0].bytes;
    bytes.push_back(std::byte{0});
    cooked.Write("Props/Box.rmesh", bytes);
    CHECK(source->Read(mesh, file) == AssetLoadError::Corrupt);
    bytes.resize(bytes.size() - 2);
    cooked.Write("Props/Box.rmesh", bytes);
    CHECK(source->Read(mesh, file) == AssetLoadError::Corrupt);
    std::filesystem::remove(cooked.Path("Props/Box.rmesh"));
    CHECK(source->Read(mesh, file) == AssetLoadError::ReadFailed);
    std::filesystem::create_directory(cooked.Path("Props/Box.rmesh"));
    CHECK(source->Read(mesh, file) == AssetLoadError::ReadFailed);

    // A .dds has no hash of its own: the source checks that of the manifest.
    std::vector<std::byte> texels = cooked.assets[2].bytes;
    texels.back() ^= std::byte{1};
    cooked.Write("Props/Box/Wood.dds", texels);
    CHECK(source->Read(texture, file) == AssetLoadError::Corrupt);
    CHECK(file.IsEmpty());
}

TEST_CASE("LooseAssetSource: a manifest that cannot be used")
{
    const ScopedTempDirectory directory;
    const std::filesystem::path manifest = directory.GetPath() / "Assets.rmanifest";
    CHECK(OpenError(directory.GetPath()) == AssetLoadError::NotFound);
    CHECK(OpenError(directory.GetPath() / "nothing") == AssetLoadError::NotFound);
    REQUIRE(FileSystem::WriteBinary(manifest, {}));
    CHECK(OpenError(directory.GetPath()) == AssetLoadError::WrongFormat);
    REQUIRE(FileSystem::WriteBinary(manifest, TestMesh().Build()));
    CHECK(OpenError(directory.GetPath()) == AssetLoadError::WrongFormat);
    std::vector<std::byte> bytes = TestManifest(TestManifest::SampleAssets()).Build();
    bytes.back() ^= std::byte{1};
    REQUIRE(FileSystem::WriteBinary(manifest, bytes));
    CHECK(OpenError(directory.GetPath()) == AssetLoadError::Corrupt);

    CVarRegistry& registry = CVarRegistry::Get();
    const CVarValue previous = registry.Find("sys.Assets.MaxFileSize")->GetValue();
    registry.Set("sys.Assets.MaxFileSize", CVarValue{std::int32_t{-5}}, CVarLayer::Runtime); // At least 1 MiB.
    REQUIRE(FileSystem::WriteBinary(manifest, std::vector<std::byte>(1024 * 1024 + 1)));
    CHECK(OpenError(directory.GetPath()) == AssetLoadError::TooLarge);
    registry.Set("sys.Assets.MaxFileSize", previous, CVarLayer::Runtime);

    std::filesystem::remove(manifest);
    std::filesystem::create_directory(manifest);
    CHECK(OpenError(directory.GetPath()) == AssetLoadError::ReadFailed);
}

TEST_CASE("LooseAssetSource: through the loader")
{
    const Cooked cooked;
    AssetLoadError error = AssetLoadError::None;
    const auto source = LooseAssetSource::Open(cooked.directory.GetPath(), error);
    REQUIRE(source != nullptr);
    ThreadPool workers(2);
    AssetLoader loader(*source, workers);
    const auto mesh = loader.Load<MeshView>(AssetId::FromPath("Props/Box.rmesh"));
    const auto texture = loader.Load<TextureView>(AssetId::FromPath("Props/Box/Wood.dds"));
    loader.Wait(mesh);
    loader.Wait(texture);
    CHECK(mesh.Get() != nullptr);
    CHECK(texture.Get() != nullptr);
}

TEST_CASE("FileSystem::ReadExact reads a file of exactly the size of the buffer")
{
    const ScopedTempDirectory directory;
    const std::filesystem::path path = directory.GetPath() / "file";
    const std::array<std::byte, 3> data{std::byte{1}, std::byte{2}, std::byte{3}};
    REQUIRE(FileSystem::WriteBinary(path, data));
    std::array<std::byte, 3> read{};
    CHECK(FileSystem::ReadExact(path, read));
    CHECK(read == data);
    CHECK_FALSE(FileSystem::ReadExact(path, std::span(read).first(2)));
    std::array<std::byte, 4> larger{};
    CHECK_FALSE(FileSystem::ReadExact(path, larger));
    CHECK_FALSE(FileSystem::ReadExact(directory.GetPath(), read));
    CHECK_FALSE(FileSystem::ReadExact(directory.GetPath() / "nothing", {}));
    REQUIRE(FileSystem::WriteBinary(path, {}));
    CHECK(FileSystem::ReadExact(path, {}));
}
