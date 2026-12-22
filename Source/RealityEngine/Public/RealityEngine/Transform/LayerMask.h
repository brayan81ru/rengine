#pragma once

#include <cstdint>

namespace reality::engine
{

// A set of layers, as in Unity: 32 at most, one bit each. Every object is in exactly one layer, and what works on
// objects, such as a camera or a ray cast, has a mask with those it is interested in.
//
// A value type.
struct LayerMask
{
    static constexpr std::uint8_t kLayerCount = 32;

    std::uint32_t m_bits = 0; // Bit n: layer n.

    static constexpr LayerMask All() noexcept { return LayerMask{0xFFFF'FFFFu}; }

    // layer: smaller than kLayerCount; otherwise the result is empty.
    static constexpr LayerMask Of(std::uint8_t layer) noexcept
    {
        return LayerMask{layer < kLayerCount ? 1u << layer : 0u};
    }

    constexpr bool Contains(std::uint8_t layer) const noexcept { return (m_bits & Of(layer).m_bits) != 0; }

    friend constexpr LayerMask operator|(LayerMask a, LayerMask b) noexcept { return LayerMask{a.m_bits | b.m_bits}; }
    friend constexpr LayerMask operator&(LayerMask a, LayerMask b) noexcept { return LayerMask{a.m_bits & b.m_bits}; }
    friend constexpr LayerMask operator~(LayerMask mask) noexcept { return LayerMask{~mask.m_bits}; }
    friend constexpr bool operator==(const LayerMask&, const LayerMask&) noexcept = default;
};

} // namespace reality::engine
