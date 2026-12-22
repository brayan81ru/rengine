#include <Texture/HalfFloat.h>

#include <bit>

namespace reality::cooker
{

std::uint16_t HalfFloat::FromFloat(float value) noexcept
{
    const auto bits = std::bit_cast<std::uint32_t>(value);
    const auto sign = static_cast<std::uint32_t>((bits >> 16) & 0x8000u);
    const std::uint32_t magnitude = bits & 0x7FFFFFFFu;
    if (magnitude > 0x7F800000u)
    {
        return 0;
    }
    if (magnitude >= 0x477FF000u) // Would round to infinity.
    {
        return static_cast<std::uint16_t>(sign | kMax);
    }
    std::uint32_t mantissa = 0;
    std::uint32_t shift = 0;
    std::uint32_t base = 0;
    if (magnitude >= 0x38800000u) // A normal half.
    {
        mantissa = magnitude - 0x38000000u;
        shift = 13;
    }
    else if (magnitude >= 0x33000000u) // A subnormal one.
    {
        mantissa = (magnitude & 0x007FFFFFu) | 0x00800000u;
        shift = 126u - (magnitude >> 23);
    }
    else
    {
        return static_cast<std::uint16_t>(sign);
    }
    base = mantissa >> shift;
    const std::uint32_t rest = mantissa & ((1u << shift) - 1u);
    const std::uint32_t half = 1u << (shift - 1);
    if (rest > half || (rest == half && (base & 1u) != 0))
    {
        ++base;
    }
    return static_cast<std::uint16_t>(sign | base);
}

float HalfFloat::ToFloat(std::uint16_t value) noexcept
{
    const std::uint32_t sign = static_cast<std::uint32_t>(value & 0x8000u) << 16;
    const std::uint32_t exponent = (value >> 10) & 0x1Fu;
    const std::uint32_t mantissa = value & 0x3FFu;
    if (exponent == 0)
    {
        const float subnormal = static_cast<float>(mantissa) / 16777216.0f; // 2^-24, exact.
        return sign != 0 ? -subnormal : subnormal;
    }
    const std::uint32_t high = exponent == 31 ? 0xFFu : exponent + 112u;
    return std::bit_cast<float>(sign | (high << 23) | (mantissa << 13));
}

} // namespace reality::cooker
