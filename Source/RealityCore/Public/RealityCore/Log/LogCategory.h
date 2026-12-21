#pragma once

#include <RealityCore/Log/LogLevel.h>

#include <atomic>

namespace reality::core
{

// Named source of log records with its own runtime threshold.
// Constant initialized, so it is usable from any static constructor.
// Categories defined with REALITY_DEFINE_LOG_CATEGORY are listed in LogCategoryRegistry.
class LogCategory
{
public:
    // name must have static storage duration.
    constexpr LogCategory(const char* name, LogLevel minLevel) noexcept
        : m_name(name)
        , m_minLevel(minLevel)
    {
    }

    LogCategory(const LogCategory&) = delete;
    LogCategory& operator=(const LogCategory&) = delete;

    const char* GetName() const noexcept { return m_name; }

    LogLevel GetMinLevel() const noexcept { return m_minLevel.load(std::memory_order_relaxed); }

    void SetMinLevel(LogLevel level) noexcept { m_minLevel.store(level, std::memory_order_relaxed); }

    // Inline: this is the whole cost of a filtered message.
    bool IsEnabled(LogLevel level) const noexcept { return level >= GetMinLevel(); }

private:
    friend class LogCategoryRegistry;

    const char* m_name;
    std::atomic<LogLevel> m_minLevel;
    // Intrusive list owned by LogCategoryRegistry, so registering never allocates.
    LogCategory* m_next = nullptr;
    std::atomic<bool> m_isRegistered{false};
};

} // namespace reality::core
