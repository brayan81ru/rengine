#include "EquirectImage.h"

#include "../../RealityCore/TestAssets.h"

#include <glm/gtc/packing.hpp>

#include <cmath>
#include <cstring>
#include <numbers>

using namespace reality::core;

namespace
{

constexpr double kPi = std::numbers::pi;

} // namespace

EquirectImage::EquirectImage(std::uint32_t usedWidth, std::uint32_t usedHeight)
    : width(usedWidth)
    , height(usedHeight)
    , texels(std::size_t{usedWidth} * usedHeight, glm::dvec3(0.0))
{
}

EquirectImage EquirectImage::Make(std::uint32_t usedWidth, std::uint32_t usedHeight,
                                  const std::function<glm::dvec3(const glm::dvec3&)>& radiance)
{
    EquirectImage image(usedWidth, usedHeight);
    for (std::uint32_t y = 0; y < usedHeight; ++y)
    {
        for (std::uint32_t x = 0; x < usedWidth; ++x)
        {
            image.At(x, y) = radiance(image.GetDirection(x, y));
        }
    }
    return image;
}

glm::dvec3 EquirectImage::GetDirection(double u, double v)
{
    const double phi = (u - 0.5) * 2.0 * kPi;
    const double theta = v * kPi;
    return {std::sin(theta) * std::sin(phi), std::cos(theta), -std::sin(theta) * std::cos(phi)};
}

glm::dvec3 EquirectImage::GetDirection(std::uint32_t x, std::uint32_t y) const
{
    return GetDirection((x + 0.5) / width, (y + 0.5) / height);
}

double EquirectImage::GetSolidAngle(std::uint32_t y) const
{
    const double top = std::cos(kPi * y / height);
    const double bottom = std::cos(kPi * (y + 1.0) / height);
    return (top - bottom) * 2.0 * kPi / width;
}

double EquirectImage::EvaluateHarmonic(std::size_t index, const glm::dvec3& d)
{
    switch (index)
    {
    case 0:
        return 1.0;
    case 1:
        return d.y;
    case 2:
        return d.z;
    case 3:
        return d.x;
    case 4:
        return d.y * d.x;
    case 5:
        return d.y * d.z;
    case 6:
        return 3.0 * d.z * d.z - 1.0;
    case 7:
        return d.z * d.x;
    default:
        return d.x * d.x - d.y * d.y;
    }
}

std::array<glm::dvec3, 9> EquirectImage::ComputeIrradiance() const
{
    // Normalization of each harmonic squared, from Sloan, "Stupid Spherical Harmonics (SH) Tricks", times the cosine
    // lobe of its band over pi.
    const std::array<double, 9> squares{1.0 / (4.0 * kPi),  3.0 / (4.0 * kPi),  3.0 / (4.0 * kPi),
                                        3.0 / (4.0 * kPi),  15.0 / (4.0 * kPi), 15.0 / (4.0 * kPi),
                                        5.0 / (16.0 * kPi), 15.0 / (4.0 * kPi), 15.0 / (16.0 * kPi)};
    std::array<glm::dvec3, 9> result{};
    for (std::size_t i = 0; i < result.size(); ++i)
    {
        glm::dvec3 sum(0.0);
        for (std::uint32_t y = 0; y < height; ++y)
        {
            for (std::uint32_t x = 0; x < width; ++x)
            {
                sum += At(x, y) * (EvaluateHarmonic(i, GetDirection(x, y)) * GetSolidAngle(y));
            }
        }
        const double cosine = i == 0 ? 1.0 : i < 4 ? 2.0 / 3.0 : 0.25;
        result[i] = sum * (squares[i] * cosine);
    }
    return result;
}

std::vector<std::byte> EquirectImage::Build() const
{
    std::vector<std::array<std::uint16_t, 4>> halves;
    for (const glm::dvec3& texel : texels)
    {
        const glm::vec3 value(texel);
        halves.push_back({glm::packHalf1x16(value.r), glm::packHalf1x16(value.g), glm::packHalf1x16(value.b),
                          glm::packHalf1x16(1.0f)});
    }
    const std::size_t byteSize = halves.size() * sizeof(halves[0]);
    std::vector<std::byte> file =
        TestTexture::Build(TestTexture::Header(DxgiFormat::R16G16B16A16Float, width, height), byteSize);
    std::memcpy(file.data() + sizeof(DdsFileHeader), halves.data(), byteSize);
    return file;
}
