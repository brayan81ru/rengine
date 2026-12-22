#pragma once

#include <RealityCore/Math/Glm.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

// An environment in equirectangular projection, with the axes of renderer::EnvironmentProxy but apart from Shaders/.
struct EquirectImage
{
    EquirectImage(std::uint32_t usedWidth, std::uint32_t usedHeight);

    // The value of each texel, from the direction of its center.
    static EquirectImage Make(std::uint32_t usedWidth, std::uint32_t usedHeight,
                              const std::function<glm::dvec3(const glm::dvec3&)>& radiance);

    glm::dvec3& At(std::uint32_t x, std::uint32_t y) { return texels[std::size_t{y} * width + x]; }
    const glm::dvec3& At(std::uint32_t x, std::uint32_t y) const { return texels[std::size_t{y} * width + x]; }

    static glm::dvec3 GetDirection(double u, double v);
    glm::dvec3 GetDirection(std::uint32_t x, std::uint32_t y) const;
    double GetSolidAngle(std::uint32_t y) const; // Of a texel of the row.

    // Of EnvironmentMaps: harmonics of 3 bands of the luminance of a white Lambertian surface.
    std::array<glm::dvec3, 9> ComputeIrradiance() const;
    static double EvaluateHarmonic(std::size_t index, const glm::dvec3& direction);

    // A .dds of one mip, in 16-bit floats.
    std::vector<std::byte> Build() const;

    std::uint32_t width;
    std::uint32_t height;
    std::vector<glm::dvec3> texels;
};
