#pragma once

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/AssetLoadError.h>
#include <RealityCore/Assets/AssetLoadStatus.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Threading/TaskHandle.h>

#include <atomic>
#include <cstddef>
#include <span>

namespace reality::core
{

// A load and its result, shared by every AssetHandle of the asset. Internal to AssetLoader and AssetHandle.
//
// Ownership: owns the file. Shared by the handles and, while it runs, by the task that loads it.
// Threads: exactly one thread completes it, with Open or Fail; after that it is immutable. Whoever sees a
// status other than Pending sees everything written before.
class AssetLoadState
{
public:
    explicit AssetLoadState(AssetId id) noexcept
        : m_id(id)
    {
    }

    virtual ~AssetLoadState() = default;

    AssetLoadState(const AssetLoadState&) = delete;
    AssetLoadState& operator=(const AssetLoadState&) = delete;

    AssetId GetId() const noexcept { return m_id; }
    AssetLoadStatus GetStatus() const noexcept { return m_status.load(std::memory_order_acquire); }

    // None while it is Pending.
    AssetLoadError GetError() const noexcept
    {
        return GetStatus() == AssetLoadStatus::Failed ? m_error : AssetLoadError::None;
    }

    TaskHandle GetTask() const noexcept { return m_task; }

    // Before any other thread, except that of the task, which must not call GetTask, knows the state.
    void SetTask(TaskHandle task) noexcept { m_task = task; }

    // Takes the file, checks it and completes the load: Ready, or Failed after releasing the file.
    void Open(AssetBuffer file) noexcept;

    void Fail(AssetLoadError error) noexcept;

private:
    virtual AssetReadResult OpenView(std::span<const std::byte> file) noexcept = 0;

    const AssetId m_id;
    TaskHandle m_task; // Null if it failed without needing a task.
    AssetBuffer m_file;
    AssetLoadError m_error = AssetLoadError::None; // Written before m_status.
    std::atomic<AssetLoadStatus> m_status{AssetLoadStatus::Pending};
};

} // namespace reality::core
