#pragma once

#include <cstdint>

namespace reality::core
{

// Precision of a CurveLut. The cooker sets it explicitly, so that its output does not depend on the configuration of
// the machine; the runtime takes it from CurveLut::GetConfiguredDesc.
struct CurveLutDesc
{
    static constexpr std::uint32_t kMinTexels = 2;
    static constexpr std::uint32_t kMaxTexels = 4096;

    std::uint32_t m_maxTexels = 256; // Clamped to the limits above.
    // Greatest difference with the curve, in each channel, relative to the range of values of that channel.
    float m_maxError = 0.002f;
};

} // namespace reality::core
