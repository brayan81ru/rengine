#include <RealityEditor/Profiler/GpuTimingRequest.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>

#include <variant>

namespace reality::editor
{
namespace
{

constexpr const char* kTimings = "r.RDG.GpuTimings";
constexpr const char* kMerge = "r.RDG.MergePasses";

// Leaves the CVar with the value while isWanted. isOurs: whether this object wrote it.
void Apply(core::CVarRegistry& registry, const char* name, bool value, bool isWanted, bool& isOurs)
{
    if (isWanted == isOurs)
    {
        return;
    }
    const core::ICVar* const cvar = registry.Find(name);
    if (cvar == nullptr)
    {
        return;
    }
    const bool isRuntime = registry.GetActiveLayer(name) == core::CVarLayer::Runtime;
    if (isWanted)
    {
        isOurs = !isRuntime
            && registry.Set(name, core::CVarValue{value}, core::CVarLayer::Runtime) == core::CVarSetResult::Applied;
        return;
    }
    isOurs = false;
    // With another value, somebody has written it in the meantime.
    if (isRuntime && cvar->GetValue() == core::CVarValue{value})
    {
        registry.Clear(name, core::CVarLayer::Runtime);
    }
}

} // namespace

GpuTimingRequest::~GpuTimingRequest()
{
    Set(false, false);
}

void GpuTimingRequest::Set(bool isMeasuring, bool isEachPass)
{
    isEachPass = isEachPass && isMeasuring;
    if (isMeasuring == m_isMeasuringAsked && isEachPass == m_isEachPassAsked)
    {
        return;
    }
    if (isMeasuring != m_isMeasuringAsked)
    {
        Apply(m_registry, kTimings, true, isMeasuring, m_isMeasuring);
        m_isMeasuringAsked = isMeasuring;
    }
    if (isEachPass != m_isEachPassAsked)
    {
        Apply(m_registry, kMerge, false, isEachPass, m_isEachPass);
        m_isEachPassAsked = isEachPass;
    }
}

} // namespace reality::editor
