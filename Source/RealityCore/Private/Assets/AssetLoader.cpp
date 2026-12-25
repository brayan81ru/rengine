#include <RealityCore/Assets/AssetLoader.h>

#include "AssetSizeLimit.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/IAssetSource.h>
#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace reality::core
{
namespace
{

// Loads kept before the expired ones are first removed; afterwards, twice the live ones.
constexpr std::size_t kFirstPurgeSize = 16;

std::string_view ToString(AssetLoadError error) noexcept
{
    switch (error)
    {
    case AssetLoadError::None:
        return "none";
    case AssetLoadError::NotFound:
        return "not found";
    case AssetLoadError::WrongType:
        return "wrong asset type";
    case AssetLoadError::TooLarge:
        return "larger than sys.Assets.MaxFileSize";
    case AssetLoadError::OutOfMemory:
        return "out of memory";
    case AssetLoadError::ReadFailed:
        return "cannot read the file";
    case AssetLoadError::Cancelled:
        return "cancelled";
    case AssetLoadError::WrongFormat:
        return "wrong format";
    case AssetLoadError::UnsupportedVersion:
        return "unsupported version";
    case AssetLoadError::UnsupportedFeature:
        return "unsupported feature";
    case AssetLoadError::Corrupt:
        return "corrupt";
    }
    return "unknown error";
}

void LogFailure(const IAssetSource& source, const AssetLoadState& state) noexcept
{
    const auto info = source.Find(state.GetId());
    if (info && !info->m_path.empty())
    {
        REALITY_LOG(LogCore, Error, "Cannot load asset \"{}\": {}", info->m_path, ToString(state.GetError()));
    }
    else
    {
        REALITY_LOG(LogCore, Error, "Cannot load asset {:#018x}: {}", state.GetId().m_value,
                    ToString(state.GetError()));
    }
}

} // namespace

struct AssetLoader::Impl
{
    struct Entry
    {
        std::weak_ptr<AssetLoadState> m_state;
        AssetType m_type = AssetType::Unknown; // Of the view of m_state.
        bool m_isStarted = false; // Its task is reading it, or has done it.
    };

    Impl(const IAssetSource& source, ThreadPool& workers) noexcept
        : m_source(source)
        , m_workers(workers)
    {
    }

    // Body of the task of a load. Without the mutex while it reads.
    void Run(const std::weak_ptr<AssetLoadState>& weak) noexcept
    {
        std::shared_ptr<AssetLoadState> state;
        {
            const std::lock_guard lock(m_mutex);
            if (m_isStopping)
            {
                return; // The destructor has already cancelled it, and the source may be gone.
            }
            state = weak.lock();
            if (!state)
            {
                return; // Every handle was dropped: nobody wants it.
            }
            // Its entry is this state: only a state that has expired or is of another type is replaced.
            m_loads.find(state->GetId().m_value)->second.m_isStarted = true;
            ++m_runningCount;
        }

        AssetBuffer file;
        if (const AssetLoadError error = m_source.Read(state->GetId(), file); error != AssetLoadError::None)
        {
            state->Fail(error);
        }
        else
        {
            state->Open(std::move(file));
        }
        if (state->GetStatus() == AssetLoadStatus::Failed)
        {
            LogFailure(m_source, *state);
        }
        state.reset();

        const std::lock_guard lock(m_mutex);
        if (--m_runningCount == 0)
        {
            m_idle.notify_all();
        }
    }

    // With the mutex held.
    void PurgeExpired()
    {
        if (m_loads.size() < m_purgeSize)
        {
            return;
        }
        std::erase_if(m_loads, [](const auto& load) { return load.second.m_state.expired(); });
        m_purgeSize = std::max(kFirstPurgeSize, m_loads.size() * 2);
    }

    const IAssetSource& m_source;
    ThreadPool& m_workers;
    std::mutex m_mutex; // Of everything below.
    std::condition_variable m_idle; // m_runningCount is zero.
    std::unordered_map<std::uint64_t, Entry> m_loads; // By id.
    std::size_t m_purgeSize = kFirstPurgeSize;
    std::size_t m_runningCount = 0;
    bool m_isStopping = false;
};

AssetLoader::AssetLoader(const IAssetSource& source, ThreadPool& workers)
    : m_impl(std::make_shared<Impl>(source, workers))
{
}

AssetLoader::~AssetLoader()
{
    Impl& impl = *m_impl;
    std::unique_lock lock(impl.m_mutex);
    impl.m_isStopping = true;
    // First the ones that have not started, so that their handles do not wait for the others.
    for (const auto& [id, load] : impl.m_loads)
    {
        const std::shared_ptr<AssetLoadState> state = load.m_state.lock();
        if (state && !load.m_isStarted && state->GetStatus() == AssetLoadStatus::Pending)
        {
            state->Fail(AssetLoadError::Cancelled);
            LogFailure(impl.m_source, *state);
        }
    }
    impl.m_idle.wait(lock, [&impl] { return impl.m_runningCount == 0; });
}

std::shared_ptr<AssetLoadState> AssetLoader::LoadState(AssetId id, AssetType type, StateFactory createState)
{
    REALITY_ASSERT(id.m_value != 0);
    Impl& impl = *m_impl;
    std::shared_ptr<AssetLoadState> state;
    {
        const std::lock_guard lock(impl.m_mutex);
        const auto found = impl.m_loads.find(id.m_value);
        std::shared_ptr<AssetLoadState> existing;
        if (found != impl.m_loads.end())
        {
            existing = found->second.m_state.lock();
            if (existing && found->second.m_type == type)
            {
                return existing;
            }
        }

        state = createState(id);
        const auto info = impl.m_source.Find(id);
        AssetLoadError error = AssetLoadError::None;
        if (!info)
        {
            error = AssetLoadError::NotFound;
        }
        else if (info->m_type != type)
        {
            error = AssetLoadError::WrongType;
        }
        else if (info->m_fileSize > AssetSizeLimit::GetBytes())
        {
            error = AssetLoadError::TooLarge;
        }

        // A failure does not replace a live load of the right type, which its task has to find.
        if (error == AssetLoadError::None || !existing)
        {
            impl.PurgeExpired();
            impl.m_loads.insert_or_assign(id.m_value, Impl::Entry{state, type, false});
        }
        if (error != AssetLoadError::None)
        {
            state->Fail(error);
        }
        else
        {
            // The task locks the mutex before anything else, so it cannot see the state half built.
            state->SetTask(impl.m_workers.Submit(
                [shared = m_impl, weak = std::weak_ptr<AssetLoadState>(state)] { shared->Run(weak); },
                TaskPriority::Background));
            return state;
        }
    }
    LogFailure(impl.m_source, *state);
    return state;
}

void AssetLoader::OpenState(AssetLoadState& state, std::span<const std::byte> file)
{
    REALITY_ASSERT(state.GetId().m_value != 0);
    AssetBuffer buffer = AssetBuffer::Allocate(file.size());
    if (buffer.IsEmpty())
    {
        state.Fail(file.empty() ? AssetLoadError::WrongFormat : AssetLoadError::OutOfMemory);
    }
    else
    {
        std::ranges::copy(file, buffer.GetBytes().begin());
        state.Open(std::move(buffer));
    }
    if (state.GetStatus() == AssetLoadStatus::Failed)
    {
        LogFailure(m_impl->m_source, state);
    }
}

void AssetLoader::WaitForTask(TaskHandle task)
{
    if (!task.IsNull())
    {
        m_impl->m_workers.Wait(task);
    }
}

} // namespace reality::core
