#include "TransientCVars.h"

#include "TransientSettings.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>
#include <cstdint>

namespace reality::rendercore
{

namespace
{

core::CVar<bool> CVarAliasing("r.RDG.TransientAliasing", true,
                              "Transient resources with separate lifetimes share memory.");
core::CVar<std::int32_t> CVarHeapSize("r.RDG.TransientHeapSize", 64,
                                      "MiB of each transient heap. Larger resources get their own memory. "
                                      "At least 1.");
core::CVar<std::int32_t> CVarRetainedGraphs("r.RDG.TransientRetainedGraphs", 8,
                                            "Graphs that an unused transient resource is kept. At least 1.");

} // namespace

std::uint64_t GetTransientRetainedGraphs()
{
    return static_cast<std::uint64_t>(std::max(CVarRetainedGraphs.Get(), 1));
}

TransientSettings GetTransientSettings()
{
    TransientSettings settings;
    settings.isAliasingEnabled = CVarAliasing.Get();
    settings.heapBytes = static_cast<std::uint64_t>(std::max(CVarHeapSize.Get(), 1)) << 20;
    settings.retainedGraphs = GetTransientRetainedGraphs();
    return settings;
}

} // namespace reality::rendercore
