#pragma once

#include <cstdint>

namespace reality::rendercore
{

// Where TransientPlacer puts a TransientBlock.
struct TransientPlacement
{
    std::uint32_t heap = 0;
    std::uint64_t offset = 0;
    bool isReusingMemory = false; // A block with an earlier lifetime uses some of the same bytes.
};

} // namespace reality::rendercore
