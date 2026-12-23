#include "Shadows/ShadowSampleDisk.h"

#include <cmath>
#include <cstddef>
#include <numbers>

namespace reality::renderer
{
namespace
{

// The golden angle: consecutive points are never aligned.
const double kTurn = std::numbers::pi * (3.0 - std::sqrt(5.0));

glm::dvec2 GetDirection(std::size_t index) noexcept
{
    const double angle = kTurn * static_cast<double>(index);
    return {std::cos(angle), std::sin(angle)};
}

} // namespace

void ShadowSampleDisk::MakeSpiral(std::span<glm::vec4> samples) noexcept
{
    glm::dvec2 sum(0.0);
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const glm::dvec2 point = GetDirection(i) * std::sqrt(static_cast<double>(i) + 0.5);
        sum += point;
        samples[i] = glm::vec4(glm::dvec4(point, sum));
    }
}

void ShadowSampleDisk::MakeSearch(std::span<glm::vec4> samples, float inner, float narrow, float outer) noexcept
{
    for (std::size_t i = 0; i < 2 * kRingSamples; ++i)
    {
        const auto reach = static_cast<double>(GetSearchReach(i < kRingSamples ? narrow : outer));
        const double angle = 2.0 * std::numbers::pi * (static_cast<double>(i) + 0.5) / static_cast<double>(kRingSamples);
        samples[i] = glm::vec4(glm::dvec4(std::cos(angle) * reach, std::sin(angle) * reach, 0.0, 0.0));
    }
    const std::span<glm::vec4> inside = samples.subspan(2 * kRingSamples);
    const double ratio = static_cast<double>(outer) / static_cast<double>(inner);
    for (std::size_t i = 0; i < inside.size(); ++i)
    {
        const double place = (static_cast<double>(i) + 0.5) / static_cast<double>(inside.size());
        const double radius = static_cast<double>(inner) * std::pow(ratio, place);
        inside[i] = glm::vec4(glm::dvec4(GetDirection(i) * radius, 0.0, 0.0));
    }
}

float ShadowSampleDisk::GetSearchReach(float outer) noexcept
{
    // The sides of the octagon touch the disc.
    return static_cast<float>(static_cast<double>(outer) / std::cos(std::numbers::pi / static_cast<double>(kRingSamples)));
}

} // namespace reality::renderer
