#include "ProceduralTexture.h"

#include <RealityCore/Math/Glm.h>

#include <cmath>

namespace reality::sandbox
{

namespace
{

// Cells of the repeating patterns along each side.
constexpr float kCells = 8.0f;

// Consecutive multiples of the golden ratio conjugate, modulo 1, are far apart.
constexpr float kGoldenRatioConjugate = 0.618034f;

glm::vec3 ColorOf(std::uint32_t number) noexcept
{
    const float hue = std::fmod(static_cast<float>(number) * kGoldenRatioConjugate, 1.0f);
    const glm::vec3 phase = glm::fract(glm::vec3(hue) + glm::vec3(1.0f, 2.0f / 3.0f, 1.0f / 3.0f));
    return glm::clamp(glm::abs(phase * 6.0f - glm::vec3(3.0f)) - glm::vec3(1.0f), 0.0f, 1.0f);
}

bool IsOdd(float value) noexcept
{
    return (static_cast<int>(std::floor(value)) & 1) != 0;
}

// How much of the color, instead of the dark background, the point has. uv in [0, 1].
float Coverage(std::uint32_t pattern, glm::vec2 uv) noexcept
{
    const glm::vec2 cell = uv * kCells;
    const glm::vec2 local = glm::fract(cell) - glm::vec2(0.5f);
    switch (pattern)
    {
    case 0: // Checker.
        return IsOdd(cell.x) != IsOdd(cell.y) ? 1.0f : 0.0f;
    case 1: // Diagonal stripes.
        return IsOdd(cell.x + cell.y) ? 1.0f : 0.0f;
    case 2: // Rings.
        return IsOdd(glm::length(uv - glm::vec2(0.5f)) * kCells * 2.0f) ? 1.0f : 0.0f;
    case 3: // Dots.
        return glm::length(local) < 0.35f ? 1.0f : 0.0f;
    case 4: // Grid.
        return glm::max(std::abs(local.x), std::abs(local.y)) > 0.3f ? 1.0f : 0.0f;
    default: // Gradient.
        return uv.x;
    }
}

} // namespace

std::vector<ProceduralTexture::Texel> ProceduralTexture::Generate(std::uint32_t number, std::uint32_t size)
{
    const glm::vec3 color = ColorOf(number);
    const glm::vec3 background(0.08f);
    std::vector<Texel> texels;
    texels.reserve(static_cast<std::size_t>(size) * size);
    for (std::uint32_t y = 0; y < size; ++y)
    {
        for (std::uint32_t x = 0; x < size; ++x)
        {
            const glm::vec2 uv = (glm::vec2(static_cast<float>(x), static_cast<float>(y)) + glm::vec2(0.5f)) /
                                 static_cast<float>(size);
            const glm::vec3 mixed = glm::mix(background, color, Coverage(number % kPatternCount, uv));
            const glm::vec3 bytes = mixed * 255.0f + glm::vec3(0.5f);
            texels.push_back({static_cast<std::uint8_t>(bytes.x), static_cast<std::uint8_t>(bytes.y),
                              static_cast<std::uint8_t>(bytes.z), 255});
        }
    }
    return texels;
}

} // namespace reality::sandbox
