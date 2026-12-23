#include "ShadowFilterControl.h"

#include "SandboxLog.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Log/Log.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>

namespace reality::sandbox
{

namespace
{

constexpr std::string_view kCVarName = "r.Shadows.Filter";
constexpr std::array<std::string_view, 3> kFilterNames = {"hard", "PCF", "PCSS"};

} // namespace

void ShadowFilterControl::Cycle(core::CVarRegistry& registry)
{
    constexpr auto kCount = static_cast<std::int32_t>(kFilterNames.size());
    const core::ICVar* const cvar = registry.Find(kCVarName);
    if (cvar == nullptr)
    {
        return;
    }
    const core::CVarValue value = cvar->GetValue();
    const std::int32_t* const filter = std::get_if<std::int32_t>(&value);
    const std::int32_t next = filter != nullptr ? (std::clamp(*filter, 0, kCount - 1) + 1) % kCount : 0;
    if (registry.Set(kCVarName, core::CVarValue{next}, core::CVarLayer::Runtime) == core::CVarSetResult::Rejected)
    {
        REALITY_LOG(LogSandbox, Info, "{} cannot be changed", kCVarName);
        return;
    }
    REALITY_LOG(LogSandbox, Info, "{} = {} ({})", kCVarName, next, kFilterNames[static_cast<std::size_t>(next)]);
}

} // namespace reality::sandbox
