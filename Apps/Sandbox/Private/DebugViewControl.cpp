#include "DebugViewControl.h"

#include "SandboxLog.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRenderer/Renderer/SceneDebugView.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <variant>

namespace reality::sandbox
{

namespace
{

constexpr std::string_view kCVarName = "r.Debug.View";
constexpr auto kViewCount = static_cast<std::int32_t>(renderer::SceneDebugView::Count);
constexpr std::array<std::string_view, kViewCount> kViewNames = {
    "final image", "base color",      "normal",        "roughness",       "metallic",         "reflectance", "occlusion",
    "emissive",    "depth",           "shadow cascades", "shadow texels", "shadow penumbra", "shadow visibility",
    "light shadow texels", "light shadow penumbra", "light shadow visibility", "light shadow count", "shadow atlas",
    "ray traced base color", "ray traced difference"};

std::int32_t Read(const core::CVarRegistry& registry)
{
    const core::ICVar* const cvar = registry.Find(kCVarName);
    if (cvar == nullptr)
    {
        return 0;
    }
    const core::CVarValue value = cvar->GetValue();
    const std::int32_t* const view = std::get_if<std::int32_t>(&value);
    return view != nullptr ? std::clamp(*view, 0, kViewCount - 1) : 0;
}

} // namespace

std::string_view DebugViewControl::GetName(const core::CVarRegistry& registry)
{
    return kViewNames[static_cast<std::size_t>(Read(registry))];
}

void DebugViewControl::Cycle(core::CVarRegistry& registry)
{
    const std::int32_t next = (Read(registry) + 1) % kViewCount;
    if (registry.Set(kCVarName, core::CVarValue{next}, core::CVarLayer::Runtime) == core::CVarSetResult::Rejected)
    {
        REALITY_LOG(LogSandbox, Info, "r.Debug.View cannot be changed in this build");
        return;
    }
    REALITY_LOG(LogSandbox, Info, "r.Debug.View = {} ({})", next, GetName(registry));
}

} // namespace reality::sandbox
