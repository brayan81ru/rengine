#include <RealityCore/Log/LogCategoryRegistry.h>

#include <atomic>

namespace reality::core
{
namespace
{

// Constant initialized: valid before any registrar runs.
constinit std::atomic<LogCategory*> g_first{nullptr};

} // namespace

LogCategory* LogCategoryRegistry::Find(std::string_view name) noexcept
{
    for (LogCategory* category = First(); category != nullptr; category = category->m_next)
    {
        if (name == category->GetName())
        {
            return category;
        }
    }
    return nullptr;
}

bool LogCategoryRegistry::SetMinLevel(std::string_view name, LogLevel level) noexcept
{
    bool isFound = false;
    ForEach([&](LogCategory& category) {
        if (name == category.GetName())
        {
            category.SetMinLevel(level);
            isFound = true;
        }
    });
    return isFound;
}

void LogCategoryRegistry::Add(LogCategory& category) noexcept
{
    // Linking a node twice would turn the list into a cycle.
    if (category.m_isRegistered.exchange(true))
    {
        return;
    }
    category.m_next = g_first.load(std::memory_order_relaxed);
    while (!g_first.compare_exchange_weak(category.m_next, &category, std::memory_order_release,
                                          std::memory_order_relaxed))
    {
    }
}

LogCategory* LogCategoryRegistry::First() noexcept
{
    return g_first.load(std::memory_order_acquire);
}

} // namespace reality::core
