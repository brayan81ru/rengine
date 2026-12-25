#pragma once

#include <cstdint>

namespace reality::engine
{

// How much of what is being loaded is there. Nothing is pending: there is nothing to wait for.
struct LoadProgress
{
    std::uint32_t m_total = 0;
    std::uint32_t m_pending = 0;
    std::uint32_t m_failed = 0; // Not pending: they will not be there.
};

} // namespace reality::engine
