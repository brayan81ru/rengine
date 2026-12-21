#pragma once

#include <RealityCore/CVar/CVarValue.h>

#include <atomic>
#include <mutex>
#include <string>
#include <utility>

namespace reality::core
{

// Thread-safe holder of the effective value of a CVar.
// Relaxed order: a value is self-contained and publishes no other data.
template <CVarValueType T>
class CVarStorage
{
public:
    explicit CVarStorage(T value) noexcept
        : m_value(value)
    {
    }

    T Load() const noexcept { return m_value.load(std::memory_order_relaxed); }
    void Store(T value) noexcept { m_value.store(value, std::memory_order_relaxed); }

private:
    std::atomic<T> m_value;
};

template <>
class CVarStorage<std::string>
{
public:
    explicit CVarStorage(std::string value) noexcept
        : m_value(std::move(value))
    {
    }

    std::string Load() const
    {
        const std::scoped_lock lock(m_mutex);
        return m_value;
    }

    void Store(std::string value)
    {
        const std::scoped_lock lock(m_mutex);
        m_value.swap(value);
    }

private:
    mutable std::mutex m_mutex;
    std::string m_value;
};

} // namespace reality::core
