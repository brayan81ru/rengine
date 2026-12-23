#include "ForwardPlus/LightGridLayout.h"

#include "ForwardPlus/LightGridSettings.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderer/Scene/RelativeCamera.h>

#include <algorithm>
#include <cmath>

namespace reality::renderer
{
namespace
{

constexpr std::uint32_t DivideUp(std::uint32_t value, std::uint32_t divisor) noexcept
{
    return value / divisor + (value % divisor != 0 ? 1u : 0u);
}

} // namespace

LightGridConstants LightGridLayout::MakeConstants(const RelativeCamera& camera, float nearPlane, rhi::Extent2D extent,
                                                  const LightGridSettings& settings, std::uint32_t lightCount) noexcept
{
    REALITY_ASSERT(!extent.IsEmpty());
    REALITY_ASSERT(nearPlane > 0.0f && nearPlane < settings.maxDistance);
    LightGridConstants constants;
    constants.view = camera.view;
    // clip.x = p[0][0] * x + p[2][0] * z and clip.w = -z = d, so x = (ndc.x + p[2][0]) / p[0][0] * d.
    const glm::mat4& p = camera.projection;
    constants.clipToView = {1.0f / p[0][0], 1.0f / p[1][1], p[2][0], p[2][1]};
    constants.gridSize = {DivideUp(extent.width, settings.tileSize), DivideUp(extent.height, settings.tileSize),
                          settings.sliceCount};
    constants.tileSize = settings.tileSize;
    // The slice 0 would start at the near plane and the last one starts at maxDistance.
    constants.sliceScale =
        static_cast<float>(settings.sliceCount - 1) / std::log2(settings.maxDistance / nearPlane);
    constants.sliceBias = -std::log2(nearPlane) * constants.sliceScale;
    constants.lightCount = lightCount;
    constants.wordsPerCell = DivideUp(lightCount, kLightsPerWord);
    return constants;
}

std::uint32_t LightGridLayout::GetWordCount(const LightGridConstants& constants) noexcept
{
    const glm::uvec3& size = constants.gridSize;
    return std::max(size.x * size.y * size.z * constants.wordsPerCell, 1u);
}

glm::uvec3 LightGridLayout::GetCell(const LightGridConstants& constants, glm::uvec2 pixel, float viewDistance) noexcept
{
    const float slice =
        std::floor(std::log2(std::max(viewDistance, 1e-30f)) * constants.sliceScale + constants.sliceBias);
    return {std::min(pixel.x / constants.tileSize, constants.gridSize.x - 1),
            std::min(pixel.y / constants.tileSize, constants.gridSize.y - 1),
            static_cast<std::uint32_t>(std::clamp(slice, 0.0f, static_cast<float>(constants.gridSize.z - 1)))};
}

} // namespace reality::renderer
