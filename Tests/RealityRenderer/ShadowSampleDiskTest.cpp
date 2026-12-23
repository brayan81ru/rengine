#include "Shadows/ShadowSampleDisk.h"
#include "SunVisibilityReference.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

using reality::renderer::ShadowSampleDisk;

namespace
{

// As Shaders/Shadows/ShadowFilter.hlsli does with the first count points.
std::vector<glm::dvec2> MakeDisk(std::span<const glm::vec4> spiral, std::size_t count)
{
    const glm::dvec2 mean = glm::dvec2(spiral[count - 1].z, spiral[count - 1].w) / static_cast<double>(count);
    std::vector<glm::dvec2> disk;
    for (std::size_t i = 0; i < count; ++i)
    {
        disk.push_back((glm::dvec2(spiral[i]) - mean) / std::sqrt(static_cast<double>(count)));
    }
    return disk;
}

} // namespace

TEST_CASE("ShadowSampleDisk: any number of points is a uniform disc, with its mean in the center")
{
    std::array<glm::vec4, 64> spiral;
    ShadowSampleDisk::MakeSpiral(spiral);
    const std::vector<glm::dvec2> one = MakeDisk(spiral, 1);
    CHECK(one[0] == glm::dvec2(0.0));
    for (std::size_t count = 8; count <= spiral.size(); ++count)
    {
        const std::vector<glm::dvec2> disk = MakeDisk(spiral, count);
        glm::dvec2 sum(0.0);
        for (const glm::dvec2& point : disk)
        {
            sum += point;
            CHECK(glm::length(point) < 1.05);
        }
        CHECK(glm::length(sum) < 1.0e-5);

        // The part that a straight edge hides, whatever its angle and its place.
        double largest = 0.0;
        for (int turn = 0; turn < 90; ++turn)
        {
            const double angle = turn * std::numbers::pi / 45.0;
            const glm::dvec2 normal(std::cos(angle), std::sin(angle));
            for (int i = -20; i <= 20; ++i)
            {
                const double offset = 0.05 * i;
                const auto inside = std::ranges::count_if(
                    disk, [&](const glm::dvec2& point) { return glm::dot(point, normal) < offset; });
                largest = std::max(largest, std::abs(static_cast<double>(inside) / static_cast<double>(count)
                                                     - SunVisibilityReference::GetHalfPlane(offset, 1.0)));
            }
        }
        CAPTURE(count);
        CHECK(largest < 2.5 / std::sqrt(static_cast<double>(count)) * 0.25 + 1.0 / static_cast<double>(count));
    }
}

TEST_CASE("ShadowSampleDisk: the search")
{
    std::array<glm::vec4, 32> samples;
    ShadowSampleDisk::MakeSearch(samples, 2.0f, 4.0f, 32.0f);
    // No straight line that touches one of the two discs leaves all of its ring at one side.
    for (const std::size_t ring : {0u, 1u})
    {
        const float radius = ring == 0 ? 4.0f : 32.0f;
        for (int turn = 0; turn < 360; ++turn)
        {
            const double angle = glm::radians(1.0 * turn);
            double farthest = 0.0;
            for (const glm::vec4& sample :
                 std::span(samples).subspan(ring * ShadowSampleDisk::kRingSamples, ShadowSampleDisk::kRingSamples))
            {
                farthest = std::max(farthest, glm::dot(glm::dvec2(sample), {std::cos(angle), std::sin(angle)}));
                CHECK(glm::length(glm::dvec2(sample)) < ShadowSampleDisk::GetSearchReach(radius) + 1.0e-4f);
            }
            CHECK(farthest > radius * 0.99999);
        }
    }
    // The others, the same for each time that the distance doubles.
    std::array<int, 4> octaves{};
    for (const glm::vec4& sample : std::span(samples).subspan(2 * ShadowSampleDisk::kRingSamples))
    {
        const double radius = glm::length(glm::dvec2(sample));
        CHECK(radius > 2.0);
        CHECK(radius < 32.0);
        ++octaves[static_cast<std::size_t>(std::log2(radius)) - 1];
    }
    CHECK(octaves == std::array<int, 4>{4, 4, 4, 4});
}
