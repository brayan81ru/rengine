#include "Deferred/TemporalJitter.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::renderer
{
namespace
{

core::CVar<std::int32_t> CVarSamples("r.TemporalJitter.Samples", 0,
                                     "Length of the sequence that moves the camera within a pixel. 0: no jitter.");

float Halton(std::uint32_t index, std::uint32_t base) noexcept
{
    float result = 0.0f;
    float fraction = 1.0f;
    for (; index > 0; index /= base)
    {
        fraction /= static_cast<float>(base);
        result += fraction * static_cast<float>(index % base);
    }
    return result;
}

} // namespace

glm::vec2 TemporalJitter::Get(std::uint64_t frame) noexcept
{
    const std::int32_t samples = std::min(CVarSamples.Get(), 1024);
    if (samples <= 0)
    {
        return glm::vec2(0.0f);
    }
    const auto index = static_cast<std::uint32_t>(frame % static_cast<std::uint64_t>(samples)) + 1;
    return {Halton(index, 2) - 0.5f, Halton(index, 3) - 0.5f};
}

} // namespace reality::renderer
