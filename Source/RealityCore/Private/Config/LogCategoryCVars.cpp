#include <RealityCore/Config/LogCategoryCVars.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarSubscription.h>
#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Log/LogCategoryRegistry.h>

#include <array>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace reality::core
{
namespace
{

// In the order of LogLevel.
constexpr std::array<std::string_view, 7> kLevelNames = {"Trace",   "Debug", "Info", "Warning",
                                                         "Error",   "Fatal", "Off"};
static_assert(kLevelNames.size() == static_cast<std::size_t>(LogLevel::Off) + 1);

std::optional<LogLevel> FindLevel(std::string_view name) noexcept
{
    for (std::size_t i = 0; i < kLevelNames.size(); ++i)
    {
        if (kLevelNames[i] == name)
        {
            return static_cast<LogLevel>(i);
        }
    }
    return std::nullopt;
}

void Apply(const char* category, const std::string& value)
{
    if (const std::optional<LogLevel> level = FindLevel(value))
    {
        LogCategoryRegistry::SetMinLevel(category, *level);
    }
    else
    {
        REALITY_LOG(LogCore, Warning, "Unknown log level '{}' for category {}", value, category);
    }
}

} // namespace

struct LogCategoryCVars::Binding
{
    Binding(const LogCategory& category, CVarRegistry& registry)
        : m_name(std::string("sys.Log.") + category.GetName() + ".Level")
        , m_cvar(m_name.c_str(), std::string(kLevelNames[static_cast<std::size_t>(category.GetMinLevel())]),
                 "Minimum level of the log category: Trace, Debug, Info, Warning, Error, Fatal or Off.",
                 CVarFlags::None, registry)
        , m_subscription(registry.Subscribe(m_cvar, [this, categoryName = category.GetName()](const ICVar&) {
            Apply(categoryName, m_cvar.Get());
        }))
    {
        Apply(category.GetName(), m_cvar.Get());
    }

    // Declaration order matters: the CVar uses the name, and the subscription the CVar.
    std::string m_name;
    CVar<std::string> m_cvar;
    CVarSubscription m_subscription;
};

LogCategoryCVars::LogCategoryCVars(CVarRegistry& registry)
{
    // Categories may share a name; they share the CVar too.
    std::set<std::string_view> names;
    LogCategoryRegistry::ForEach([&](LogCategory& category) {
        if (names.insert(category.GetName()).second)
        {
            m_bindings.push_back(std::make_unique<Binding>(category, registry));
        }
    });
}

LogCategoryCVars::~LogCategoryCVars() = default;

} // namespace reality::core
