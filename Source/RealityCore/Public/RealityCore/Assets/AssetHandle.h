#pragma once

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetLoadError.h>
#include <RealityCore/Assets/AssetLoadStatus.h>
#include <RealityCore/Assets/AssetView.h>
#include <RealityCore/Assets/TypedAssetLoadState.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Threading/TaskHandle.h>

#include <memory>
#include <utility>

namespace reality::core
{

// An asset that AssetLoader is loading or has loaded, such as AssetHandle<MeshView>.
//
// Ownership: shared. The whole file stays in memory until the last handle to it is destroyed, so whoever only
// needs it to fill GPU resources should drop its handle after the copy. Dropping every handle before the load
// starts cancels it.
// Lifetime: it may outlive the AssetLoader and its source.
// Threads: a value type; copies may be used and destroyed on any thread, such as one sent to the Render Thread.
template <AssetView T>
class AssetHandle
{
public:
    AssetHandle() noexcept = default; // Null.

    bool IsNull() const noexcept { return m_state == nullptr; }

    // Not of a null handle (asserted).
    AssetId GetId() const noexcept
    {
        REALITY_ASSERT(m_state != nullptr);
        return m_state->GetId();
    }

    // It may change at any moment while it is Pending. Not of a null handle (asserted).
    AssetLoadStatus GetStatus() const noexcept
    {
        REALITY_ASSERT(m_state != nullptr);
        return m_state->GetStatus();
    }

    // None unless the status is Failed. Not of a null handle (asserted).
    AssetLoadError GetError() const noexcept
    {
        REALITY_ASSERT(m_state != nullptr);
        return m_state->GetError();
    }

    // nullptr unless the status is Ready, also if the handle is null. Valid while any handle to it exists.
    const T* Get() const noexcept
    {
        return m_state != nullptr && m_state->GetStatus() == AssetLoadStatus::Ready ? &m_state->GetView() : nullptr;
    }

    // The task that loads it, as a dependency of another task that uses the asset. That one must have
    // TaskPriority::Background, like the load, and must check the status, because the load may fail.
    TaskHandle GetTask() const noexcept { return m_state != nullptr ? m_state->GetTask() : TaskHandle(); }

    friend bool operator==(const AssetHandle&, const AssetHandle&) noexcept = default;

private:
    friend class AssetLoader;

    explicit AssetHandle(std::shared_ptr<const TypedAssetLoadState<T>> state) noexcept
        : m_state(std::move(state))
    {
    }

    std::shared_ptr<const TypedAssetLoadState<T>> m_state;
};

} // namespace reality::core
