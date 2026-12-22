#include "Culling/LodMetric.h"

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <cstddef>
#include <limits>

namespace reality::renderer
{

float LodMetric::GetErrorScale(const glm::mat4& projection, std::uint32_t heightPixels, float maxErrorPixels) noexcept
{
    REALITY_ASSERT(maxErrorPixels > 0.0f);
    return projection[1][1] * static_cast<float>(heightPixels) / 2.0f / maxErrorPixels;
}

float LodMetric::GetDistance(const glm::vec3& center, float radius, float minDistance) noexcept
{
    return std::max(glm::length(center) - radius, minDistance);
}

bool LodMetric::IsAcceptable(float error, float maxScale, float errorScale, float distance) noexcept
{
    constexpr float kLargest = std::numeric_limits<float>::max();
    const float projected = error * maxScale * errorScale;
    return error < kLargest && projected <= kLargest && projected <= distance;
}

std::uint32_t LodMetric::SelectLod(std::span<const float> errors, float maxScale, float errorScale,
                                   float distance) noexcept
{
    REALITY_ASSERT(!errors.empty());
    for (std::size_t lod = errors.size(); lod-- > 1;)
    {
        if (IsAcceptable(errors[lod], maxScale, errorScale, distance))
        {
            return static_cast<std::uint32_t>(lod);
        }
    }
    return 0;
}

} // namespace reality::renderer
