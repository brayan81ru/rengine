#include "TransientCVars.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::rendercore
{

namespace
{

core::CVar<std::int32_t> CVarRetainedGraphs("r.RDG.TransientRetainedGraphs", 8,
                                            "Graphs that an unused transient resource is kept. At least 1.");

} // namespace

std::uint64_t GetTransientRetainedGraphs()
{
    return static_cast<std::uint64_t>(std::max(CVarRetainedGraphs.Get(), 1));
}

} // namespace reality::rendercore
