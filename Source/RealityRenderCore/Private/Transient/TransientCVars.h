#pragma once

#include <cstdint>

namespace reality::rendercore
{

struct TransientSettings;

// r.RDG.TransientRetainedGraphs, clamped: graphs that something unused is kept. Shared by the pool and the
// framebuffers of the executor.
std::uint64_t GetTransientRetainedGraphs();

// The current values of the r.RDG.Transient* CVars, clamped.
TransientSettings GetTransientSettings();

} // namespace reality::rendercore
