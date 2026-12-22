#pragma once

#include <cstdint>

namespace reality::rendercore
{

// All of them run on the graphics queue: a dedicated compute queue is optional (MoltenVK has none) and
// NVRHI does not transfer the ownership of resources between queue families.
enum class RdgPassKind : std::uint8_t
{
    Raster,  // Draws to its attachments, at least one. The only kind that can be merged.
    Compute, // Dispatches, and also copies and clears.
    Copy     // Copies, resolves, clears and writes from the CPU.
};

} // namespace reality::rendercore
