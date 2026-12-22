#include "FakeAssetSource.h"
#include "MemoryLogSink.h"
#include "ScopedLogSink.h"
#include "TestAssets.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace reality::core;

static_assert(AssetView<MeshView> && AssetView<MaterialView> && AssetView<TextureView>);

namespace
{

// One worker, so that the loads run one after another, in order.
struct LoaderFixture
{
    FakeAssetSource source;
    AssetId mesh = source.Add({"Box.rmesh", AssetType::Mesh, TestMesh().Build(), 0, {}});
    AssetId material = source.Add({"Box.rmat", AssetType::Material, TestMaterial().Build(), 0, {}});
    AssetId texture = source.Add({"Wood.dds", AssetType::Texture, TestTexture::Sample(), 0, {}});
    std::shared_ptr<MemoryLogSink> log = std::make_shared<MemoryLogSink>();
    ScopedLogSink scopedLog{log};
    ThreadPool workers{1};
    AssetLoader loader{source, workers};

    // Errors logged that contain text.
    std::size_t CountErrors(const std::string& text) const
    {
        return static_cast<std::size_t>(
            std::count_if(log->m_entries.begin(), log->m_entries.end(), [&text](const auto& entry) {
                return entry.m_level == LogLevel::Error && entry.m_message.find(text) != std::string::npos;
            }));
    }
};

} // namespace

TEST_CASE("AssetLoader: loads each kind of asset")
{
    LoaderFixture f;
    const AssetHandle<MeshView> mesh = f.loader.Load<MeshView>(f.mesh);
    const AssetHandle<MaterialView> material = f.loader.Load<MaterialView>(f.material);
    const AssetHandle<TextureView> texture = f.loader.Load<TextureView>(f.texture);
    f.loader.Wait(mesh);
    f.loader.Wait(material);
    f.loader.Wait(texture);
    REQUIRE(mesh.Get() != nullptr);
    CHECK(mesh.GetId() == f.mesh);
    CHECK(mesh.GetStatus() == AssetLoadStatus::Ready);
    CHECK(mesh.GetError() == AssetLoadError::None);
    CHECK(mesh.Get()->GetLods().size() == 2);
    REQUIRE(material.Get() != nullptr);
    CHECK(material.Get()->GetShader() == "Core_PBR");
    REQUIRE(texture.Get() != nullptr);
    CHECK(texture.Get()->GetMipCount() == 4);
    CHECK(f.log->m_entries.empty());

    const AssetHandle<MeshView> null;
    CHECK(null.IsNull());
    CHECK(null.Get() == nullptr);
    CHECK(null.GetTask().IsNull());
    f.loader.Wait(null);
}

TEST_CASE("AssetLoader: handles share a load, and it is loaded again after the last one")
{
    LoaderFixture f;
    f.source.CloseGate();
    AssetHandle<MeshView> first = f.loader.Load<MeshView>(f.mesh);
    AssetHandle<MeshView> second = f.loader.Load<MeshView>(f.mesh);
    CHECK(first == second);
    CHECK(first.GetStatus() == AssetLoadStatus::Pending);
    CHECK(first.Get() == nullptr);
    CHECK(first.GetError() == AssetLoadError::None);
    f.source.OpenGate();
    f.loader.Wait(first);
    CHECK(f.loader.Load<MeshView>(f.mesh) == first);
    CHECK(f.source.GetReadCount(f.mesh) == 1);

    const MeshView* const view = first.Get();
    first = {};
    CHECK(second.Get() == view);
    second = {};
    const AssetHandle<MeshView> again = f.loader.Load<MeshView>(f.mesh);
    f.loader.Wait(again);
    CHECK(again.Get() != nullptr);
    CHECK(f.source.GetReadCount(f.mesh) == 2);
}

TEST_CASE("AssetLoader: dropping every handle before the load starts cancels it")
{
    LoaderFixture f;
    f.source.CloseGate();
    const AssetHandle<MeshView> running = f.loader.Load<MeshView>(f.mesh);
    f.source.WaitForReads(1);
    AssetHandle<TextureView> dropped = f.loader.Load<TextureView>(f.texture);
    const TaskHandle task = dropped.GetTask();
    dropped = {};
    f.source.OpenGate();
    f.workers.Wait(task);
    CHECK(f.source.GetReadCount(f.texture) == 0);
    CHECK(f.log->m_entries.empty());
}

TEST_CASE("AssetLoader: the destructor cancels what has not started and waits for what has")
{
    LoaderFixture f;
    std::optional<AssetLoader> loader(std::in_place, f.source, f.workers);
    f.source.CloseGate();
    const AssetHandle<MeshView> running = loader->Load<MeshView>(f.mesh);
    f.source.WaitForReads(1);
    const AssetHandle<TextureView> queued = loader->Load<TextureView>(f.texture);
    // The gate opens only once the queued one is cancelled, which the destructor does before waiting.
    std::thread opener([&f, &queued] {
        while (queued.GetStatus() == AssetLoadStatus::Pending)
        {
            std::this_thread::yield();
        }
        f.source.OpenGate();
    });
    loader.reset();
    opener.join();
    CHECK(running.GetStatus() == AssetLoadStatus::Ready);
    CHECK(running.Get() != nullptr);
    CHECK(queued.GetStatus() == AssetLoadStatus::Failed);
    CHECK(queued.GetError() == AssetLoadError::Cancelled);
    f.workers.Wait(queued.GetTask());
    CHECK(f.source.GetReadCount(f.texture) == 0);
    CHECK(f.CountErrors("\"Wood.dds\": cancelled") == 1);
}

TEST_CASE("AssetLoader: a handle outlives the loader and the source")
{
    ThreadPool workers(2);
    AssetHandle<MeshView> mesh;
    {
        FakeAssetSource source;
        const AssetId id = source.Add({"Box.rmesh", AssetType::Mesh, TestMesh().Build(), 0, {}});
        AssetLoader loader(source, workers);
        mesh = loader.Load<MeshView>(id);
        loader.Wait(mesh);
    }
    REQUIRE(mesh.Get() != nullptr);
    CHECK(mesh.Get()->GetStreams(0).m_positions.size() == 4);
    CHECK(mesh.Get()->GetString(mesh.Get()->GetMaterialSlots()[0].m_name) == "Painted");
}

TEST_CASE("AssetLoader: failures")
{
    LoaderFixture f;
    const AssetId unnamed = f.source.Add({"", AssetType::Mesh, {std::byte{1}}, 0, {}});
    const AssetId large =
        f.source.Add({"Large.rmesh", AssetType::Mesh, TestMesh().Build(), 2 * 1024 * 1024, {}});
    const AssetId unreadable =
        f.source.Add({"Gone.rmesh", AssetType::Mesh, TestMesh().Build(), 0, AssetLoadError::ReadFailed});
    std::vector<std::byte> bytes = TestMesh().Build();
    bytes.back() ^= std::byte{1};
    const AssetId corrupt = f.source.Add({"Bad.rmesh", AssetType::Mesh, bytes, 0, {}});

    const AssetId missing = AssetId::FromPath("Missing.rmesh");
    const AssetHandle<MeshView> notFound = f.loader.Load<MeshView>(missing);
    CHECK(notFound.GetStatus() == AssetLoadStatus::Failed);
    CHECK(notFound.GetError() == AssetLoadError::NotFound);
    CHECK(notFound.Get() == nullptr);
    CHECK(notFound.GetTask().IsNull());
    CHECK(f.loader.Load<MeshView>(missing) == notFound); // Shared, and logged once.
    CHECK(f.CountErrors("not found") == 1);
    // Another view of the same id does not get the state of the first one.
    CHECK(f.loader.Load<TextureView>(missing).GetError() == AssetLoadError::NotFound);

    const AssetHandle<TextureView> wrong = f.loader.Load<TextureView>(f.mesh);
    CHECK(wrong.GetError() == AssetLoadError::WrongType);
    const AssetHandle<MeshView> right = f.loader.Load<MeshView>(f.mesh);
    CHECK(f.loader.Load<TextureView>(f.mesh).GetError() == AssetLoadError::WrongType);
    CHECK(f.loader.Load<MeshView>(f.mesh) == right);
    f.loader.Wait(right);
    CHECK(right.Get() != nullptr);

    CVarRegistry& registry = CVarRegistry::Get();
    const CVarValue previous = registry.Find("sys.Assets.MaxFileSize")->GetValue();
    registry.Set("sys.Assets.MaxFileSize", CVarValue{std::int32_t{1}}, CVarLayer::Runtime);
    const AssetHandle<MeshView> tooLarge = f.loader.Load<MeshView>(large);
    CHECK(tooLarge.GetError() == AssetLoadError::TooLarge);
    CHECK(f.source.GetReadCount(large) == 0);
    registry.Set("sys.Assets.MaxFileSize", previous, CVarLayer::Runtime);

    const AssetHandle<MeshView> failed = f.loader.Load<MeshView>(unreadable);
    const AssetHandle<MeshView> damaged = f.loader.Load<MeshView>(corrupt);
    const AssetHandle<MeshView> garbage = f.loader.Load<MeshView>(unnamed);
    f.loader.Wait(failed);
    f.loader.Wait(damaged);
    f.loader.Wait(garbage);
    CHECK(failed.GetError() == AssetLoadError::ReadFailed);
    CHECK(damaged.GetError() == AssetLoadError::Corrupt);
    CHECK(damaged.Get() == nullptr);
    CHECK(garbage.GetError() == AssetLoadError::WrongFormat);
    CHECK(f.loader.Load<MeshView>(corrupt) == damaged); // Kept: not tried again.
    CHECK(f.CountErrors("\"Gone.rmesh\": cannot read the file") == 1);
    CHECK(f.CountErrors("\"Bad.rmesh\": corrupt") == 1);
    CHECK(f.CountErrors("larger than sys.Assets.MaxFileSize") == 1);
    CHECK(f.CountErrors("0x") == 3); // Without path: the two of the missing one and the unnamed one.
}

TEST_CASE("AssetLoader: the task of a load as a dependency, and loads from tasks")
{
    FakeAssetSource source;
    const AssetId mesh = source.Add({"Box.rmesh", AssetType::Mesh, TestMesh().Build(), 0, {}});
    const AssetId material = source.Add({"Box.rmat", AssetType::Material, TestMaterial().Build(), 0, {}});
    ThreadPool workers(3);
    AssetLoader loader(source, workers);

    source.CloseGate();
    const AssetHandle<MeshView> handle = loader.Load<MeshView>(mesh);
    AssetHandle<MaterialView> fromTask;
    std::atomic<bool> wasReady = false;
    const TaskHandle dependency = handle.GetTask();
    const TaskHandle dependent = workers.Submit(
        [&] {
            wasReady = handle.GetStatus() == AssetLoadStatus::Ready;
            fromTask = loader.Load<MaterialView>(material);
        },
        TaskPriority::Background, {&dependency, 1});
    CHECK_FALSE(workers.IsComplete(dependent));
    source.OpenGate();
    workers.Wait(dependent);
    CHECK(wasReady.load());
    loader.Wait(fromTask);
    CHECK(fromTask.Get() != nullptr);
}

TEST_CASE("AssetLoader: many threads loading and dropping")
{
    FakeAssetSource source;
    std::vector<AssetId> ids;
    for (int i = 0; i < 64; ++i)
    {
        ids.push_back(source.Add(
            {std::to_string(i) + ".dds", AssetType::Texture, TestTexture::Sample(), 0, {}}));
    }
    ThreadPool workers(4);
    std::atomic<int> failures = 0;
    for (int round = 0; round < 3; ++round)
    {
        std::vector<AssetHandle<TextureView>> kept;
        {
            AssetLoader loader(source, workers);
            std::vector<std::thread> threads;
            for (std::uint32_t thread = 0; thread < 4; ++thread)
            {
                threads.emplace_back([&, thread] {
                    for (std::uint32_t i = 0; i < 500; ++i)
                    {
                        const AssetHandle<TextureView> handle =
                            loader.Load<TextureView>(ids[(i * 7 + thread * 13) % ids.size()]);
                        if (i % 5 == 0)
                        {
                            loader.Wait(handle);
                            failures += handle.Get() == nullptr ? 1 : 0;
                        }
                    }
                });
            }
            for (std::thread& thread : threads)
            {
                thread.join();
            }
            for (const AssetId id : ids)
            {
                kept.push_back(loader.Load<TextureView>(id));
            }
        } // With loads pending.
        for (const AssetHandle<TextureView>& handle : kept)
        {
            const AssetLoadStatus status = handle.GetStatus();
            failures += status == AssetLoadStatus::Pending ? 1 : 0;
            failures += status == AssetLoadStatus::Failed && handle.GetError() != AssetLoadError::Cancelled ? 1 : 0;
        }
    }
    CHECK(failures.load() == 0);
}
