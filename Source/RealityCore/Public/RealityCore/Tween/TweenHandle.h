#pragma once

#include <cstdint>

namespace reality::core
{

// Identifies a sequence in its TweenPlayer. It does not own it: once the sequence ends the handle refers to nothing,
// and using it is harmless.
struct TweenHandle
{
    std::uint32_t m_index = 0;
    std::uint32_t m_generation = 0; // Zero: no sequence.

    friend constexpr bool operator==(const TweenHandle&, const TweenHandle&) noexcept = default;
};

} // namespace reality::core
