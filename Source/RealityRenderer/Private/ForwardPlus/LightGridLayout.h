#pragma once

#include "ShaderTypes/LightGridConstants.h"

#include <RealityCore/Math/Glm.h>
#include <RealityRHI/Platform/Extent2D.h>

#include <cstdint>

namespace reality::renderer
{

struct LightGridSettings;
struct RelativeCamera;

// The shape of the grid: tiles of the screen times slices of distance. The slices grow exponentially, so that the cells
// are about as deep as they are wide; the first one starts at the camera and ends where the second one begins.
//
// Source: Sousa and Geffroy, "The Devil is in the Details: idTech 666", SIGGRAPH 2016. Pure functions: the tests compare
// them with Shaders/ForwardPlus/LightGrid.hlsli.
class LightGridLayout
{
public:
    static constexpr std::uint32_t kLightsPerWord = 32;

    LightGridLayout() = delete;

    // extent: of the image, not empty (asserted). nearPlane: meters, less than the distance of the last slice.
    static LightGridConstants MakeConstants(const RelativeCamera& camera, float nearPlane, rhi::Extent2D extent,
                                            const LightGridSettings& settings, std::uint32_t lightCount) noexcept;

    // The words of 32 bits of the masks of all the cells. At least 1, because a buffer cannot be empty.
    static std::uint32_t GetWordCount(const LightGridConstants& constants) noexcept;

    // Cell of a pixel at a distance along the view direction, in meters.
    static glm::uvec3 GetCell(const LightGridConstants& constants, glm::uvec2 pixel, float viewDistance) noexcept;
};

} // namespace reality::renderer
