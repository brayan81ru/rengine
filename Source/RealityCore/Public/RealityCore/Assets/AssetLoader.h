#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/AssetLoadState.h>
#include <RealityCore/Assets/AssetView.h>
#include <RealityCore/Assets/TypedAssetLoadState.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Threading/TaskHandle.h>

#include <cstddef>
#include <memory>
#include <span>

namespace reality::core
{

class IAssetSource;
class ThreadPool;

// Loads cooked assets in workers and checks them. The result is CPU memory: creating GPU resources with it is
// for the layers above.
//
//   AssetHandle<MeshView> mesh = loader.Load<MeshView>(AssetId::FromPath("Characters/Hero.rmesh"));
//   ...
//   if (const MeshView* view = mesh.Get()) { ... }
//
// Only the asset that is asked for is loaded, not its dependencies: ask for the materials of a mesh and the
// textures of a material by their ids, once it is ready or beforehand, with AssetInfo::m_dependencies.
//
// Each load is one task of TaskPriority::Background, so there are at most as many files being read as workers.
//
// It keeps nothing alive: an asset is shared by all its handles, and is loaded again if it is asked for after
// the last one has gone. The same goes for a failed one, so keep its handle to avoid trying again.
//
// CVar sys.Assets.MaxFileSize: MiB of the largest file that is accepted, to bound the memory that a damaged
// manifest can ask for. Read by every Load. Defaults to 1024, at least 1.
//
// Ownership: the application. It owns the loads that have not finished.
// Lifetime: the source and the ThreadPool must outlive it. The handles may outlive it.
// Threads: Load is safe from any thread, tasks included. See Wait and the destructor.
class AssetLoader
{
public:
    AssetLoader(const IAssetSource& source, ThreadPool& workers);

    // Waits for the loads that are running. Those that had not started become Failed, with Cancelled: no
    // handle is Pending afterwards. No other thread may use the loader meanwhile. Not from a task of the pool.
    ~AssetLoader();

    AssetLoader(const AssetLoader&) = delete;
    AssetLoader& operator=(const AssetLoader&) = delete;

    // Never blocks for the disk and never returns a null handle. If someone has a handle to the asset, the
    // result shares it. If it is not in the source, is of another type or is too large, the handle is already
    // Failed. Every load that fails is logged once as an error, with the path or, without it, the id.
    //
    // id: not zero, which means that there is no asset (asserted).
    template <AssetView T>
    [[nodiscard]] AssetHandle<T> Load(AssetId id)
    {
        return AssetHandle<T>(std::static_pointer_cast<const TypedAssetLoadState<T>>(
            LoadState(id, T::kAssetType, &CreateState<T>)));
    }

    // A file that is in memory, such as a material that has not been saved, checked at once on the calling thread as
    // a load would. file is copied. It is not shared: Load does not give it. The source only names it in the log.
    //
    // id: not zero (asserted).
    template <AssetView T>
    [[nodiscard]] AssetHandle<T> Open(AssetId id, std::span<const std::byte> file)
    {
        std::shared_ptr<AssetLoadState> state = CreateState<T>(id);
        OpenState(*state, file);
        return AssetHandle<T>(std::static_pointer_cast<const TypedAssetLoadState<T>>(std::move(state)));
    }

    // Returns once the handle is not Pending. For loading screens and tests, not for every frame: the calling
    // thread helps, by running tasks of the pool, see ThreadPool::Wait. Not from a task of the pool, because
    // the load may be of another task, which would deadlock: use AssetHandle::GetTask as a dependency.
    //
    // handle: of this loader, or null, which returns at once.
    template <AssetView T>
    void Wait(const AssetHandle<T>& handle)
    {
        WaitForTask(handle.GetTask());
    }

private:
    using StateFactory = std::shared_ptr<AssetLoadState> (*)(AssetId id);

    template <AssetView T>
    static std::shared_ptr<AssetLoadState> CreateState(AssetId id)
    {
        return std::make_shared<TypedAssetLoadState<T>>(id);
    }

    std::shared_ptr<AssetLoadState> LoadState(AssetId id, AssetType type, StateFactory createState);
    void WaitForTask(TaskHandle task);
    void OpenState(AssetLoadState& state, std::span<const std::byte> file);

    struct Impl;
    std::shared_ptr<Impl> m_impl; // Shared with the queued tasks, which may start after the loader is destroyed.
};

} // namespace reality::core
