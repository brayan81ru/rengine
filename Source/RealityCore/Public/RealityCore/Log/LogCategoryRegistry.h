#pragma once

#include <RealityCore/Log/LogCategory.h>
#include <RealityCore/Log/LogLevel.h>

#include <string_view>

namespace reality::core
{

// Every category defined with REALITY_DEFINE_LOG_CATEGORY, to list them and reach them by name
// (console, configuration files). Thread-safe, lock-free and allocation free.
// Categories register during the dynamic initialization of their translation unit, so another
// static constructor may not see them yet. They are never removed: unloading a module that
// defines categories is not supported.
class LogCategoryRegistry
{
public:
    // Exact, case sensitive match. nullptr if there is none.
    static LogCategory* Find(std::string_view name) noexcept;

    // Applies to every category with that name. false if there is none.
    static bool SetMinLevel(std::string_view name, LogLevel level) noexcept;

    // Calls visitor(LogCategory&) once per category, in unspecified order.
    template <class Visitor>
    static void ForEach(Visitor&& visitor)
    {
        for (LogCategory* category = First(); category != nullptr; category = category->m_next)
        {
            visitor(*category);
        }
    }

private:
    friend class LogCategoryRegistrar;

    static void Add(LogCategory& category) noexcept;
    static LogCategory* First() noexcept;
};

} // namespace reality::core
