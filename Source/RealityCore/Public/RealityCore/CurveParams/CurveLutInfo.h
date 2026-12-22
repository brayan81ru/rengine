#pragma once

#include <RealityCore/CurveParams/CurveExtrapolation.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// What a shader needs, besides the texels, to sample a CurveLut. Its layout is that of four 32-bit values in HLSL, so
// it can be copied as it is to a buffer and to cooked files.
//
// The shader must do the same as CurveLut::Sample:
//
//   x = (time - startTime) * inverseDuration
//   if x is outside [0, 1], apply the extrapolation of that side:
//     Clamp:  saturate(x)
//     Repeat: x - floor(x)
//     Mirror: 1 - abs(1 - (x - 2 * floor(x / 2)))
//   position = x * (texelCount - 1); index = min(uint(position), texelCount - 2)
//   lerp(texel[index], texel[index + 1], position - index)
//
// Load both texels and interpolate in the shader: the filter of a sampler has only 8 bits of fraction.
struct CurveLutInfo
{
    float m_startTime = 0.0f;
    float m_inverseDuration = 0.0f; // Zero if the curve has no duration.
    std::uint32_t m_texelCount = 0; // At least CurveLutDesc::kMinTexels once baked.
    CurveExtrapolation m_before = CurveExtrapolation::Clamp; // Bits 0 to 7 of the last value.
    CurveExtrapolation m_after = CurveExtrapolation::Clamp; // Bits 8 to 15.
    std::uint16_t m_reserved = 0;
};

static_assert(sizeof(CurveLutInfo) == 16 && alignof(CurveLutInfo) == 4);
static_assert(offsetof(CurveLutInfo, m_texelCount) == 8);
static_assert(offsetof(CurveLutInfo, m_before) == 12);
static_assert(offsetof(CurveLutInfo, m_after) == 13);
static_assert(std::is_trivially_copyable_v<CurveLutInfo> && std::is_standard_layout_v<CurveLutInfo>);

} // namespace reality::core
