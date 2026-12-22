#pragma once

#include <cstdint>

namespace reality::rendercore
{

// r.RDG.TransientRetainedGraphs, clamped: graphs that something unused is kept. Shared by the pool and the
// framebuffers of the executor.
std::uint64_t GetTransientRetainedGraphs();

} // namespace reality::rendercore
