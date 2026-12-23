// The penumbra of PCSS against the exact one of a straight edge, and against rays traced in the CPU for everything else.
// See docs/architecture/shadows.md.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "../SunVisibilityReference.h"
#include "ShadowFixture.h"

#include "Shadows/CascadeLayout.h"
#include "Shadows/CascadeSettings.h"
#include "Shadows/ShadowFilterSettings.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace reality;
using core::AssetId;
using renderer::CascadeSettings;
using Point = ShadowFixture::Point;
using Result = ShadowFixture::Result;
using Triangle = SunVisibilityReference::Triangle;

namespace
{

double GetRandom(std::mt19937& random, double low, double high)
{
    return low + (high - low) * (static_cast<double>(random()) / 4294967296.0);
}

renderer::CascadeLayout::Shapes GetShapes()
{
    return renderer::CascadeLayout::MakeShapes(CascadeSettings::FromCVars(CascadeSettings::kMaxResolution),
                                               renderer::ShadowFilterSettings::FromCVars().GetReach());
}

struct PenumbraFixture : ShadowFixture
{
    explicit PenumbraFixture(rhi::Device& usedDevice)
        : ShadowFixture(usedDevice)
        , material(AddMaterial("Opaque", MaterialBuilder()))
        , quad(AddMesh("Quad", MeshSource::Quad()))
        , box(AddMesh("Box", MeshSource::Box()))
    {
        AddGround(quad, material, 400.0);
    }

    // In the maps and in the reference.
    void AddBox(const glm::dvec3& center, const glm::dvec3& halfSize, double turn)
    {
        const glm::dquat rotation = glm::angleAxis(turn, glm::dvec3(0.0, 1.0, 0.0));
        AddStatic(box, material, center, halfSize, rotation);
        const MeshSource mesh = MeshSource::Box();
        for (std::size_t i = 0; i < mesh.indices.size(); i += 3)
        {
            const auto corner = [&](std::size_t index) {
                return center + rotation * (glm::dvec3(mesh.vertices[mesh.indices[i + index]].position) * halfSize);
            };
            triangles.push_back({corner(0), corner(1), corner(2)});
        }
    }

    AssetId material;
    AssetId quad;
    AssetId box;
    std::vector<Triangle> triangles;
};

// Where a curve that grows goes through a value.
double FindCrossing(std::span<const double> offsets, std::span<const double> values, double value)
{
    for (std::size_t i = 1; i < values.size(); ++i)
    {
        if (values[i - 1] < value && values[i] >= value)
        {
            return glm::mix(offsets[i - 1], offsets[i], (value - values[i - 1]) / (values[i] - values[i - 1]));
        }
    }
    return 1.0e9;
}

} // namespace

TEST_CASE("Shadow penumbra: a straight edge has the exact one, at any distance and with any size of the Sun")
{
    RunValidated([](rhi::Device& device) {
        PenumbraFixture f(device);
        const std::size_t edge = f.scene.meshes.size();
        f.AddStatic(f.quad, f.material, {});
        const glm::dvec3 toLight = glm::normalize(glm::dvec3(0.45, 0.8, 0.3));
        f.SetSun(toLight);
        const glm::dvec3 right = glm::normalize(glm::cross(toLight, glm::dvec3(0.0, 0.0, 1.0)));
        const glm::dvec3 up = glm::cross(right, toLight);
        const renderer::CascadeLayout::Shapes shapes = GetShapes();
        const float minRadius = renderer::ShadowFilterSettings::FromCVars().minRadius;
        constexpr double kHalfSize = 20.0;
        constexpr int kOffsets = 161;
        constexpr int kRows = 12;
        for (const double degrees : {0.2666, 0.545, 2.0})
        {
            f.scene.directionalLights[0].angularRadius = static_cast<float>(glm::radians(degrees));
            for (const double distance : {1.0, 5.0, 20.0, 60.0, 200.0})
            {
                double largest = 0.0;
                double narrowest = 1.0e9;
                double widest = 0.0;
                double steepest = 0.0;
                double back = 0.0;
                // Neither narrower than the texels nor wider than what the far layer reads.
                const double radius = std::clamp(distance * std::tan(glm::radians(degrees)), minRadius * shapes[0].texelSize,
                                                 24.0 * shapes[2].texelSize);
                // The texel of the map where that penumbra is read.
                std::size_t map = 0;
                while (map < 2 && radius > 24.001 * shapes[map].texelSize)
                {
                    ++map;
                }
                const double texel = shapes[map].texelSize;
                for (int turn = 0; turn < 8; ++turn)
                {
                    const double angle = 0.1 + 0.785 * turn;
                    const glm::dvec3 out = right * std::cos(angle) + up * std::sin(angle);
                    const glm::dvec3 along = glm::cross(toLight, out);
                    const glm::dvec3 base(1.5, 0.0, -2.0);
                    core::WorldTransform& transform = f.scene.meshes[edge].world;
                    transform.m_position = base + toLight * distance - out * kHalfSize;
                    transform.m_scale = {kHalfSize, kHalfSize, 1.0};
                    transform.m_rotation = glm::quat_cast(glm::dmat3(out, along, glm::cross(out, along)));
                    std::vector<Point> points;
                    std::vector<double> offsets;
                    std::vector<double> expected;
                    for (int i = 0; i < kOffsets; ++i)
                    {
                        const double offset = (i / (kOffsets - 1.0) * 2.0 - 1.0) * 1.5 * radius;
                        offsets.push_back(offset);
                        for (int row = 0; row < kRows; ++row)
                        {
                            glm::dvec3 position = out * offset + along * (0.0137 * row);
                            const double rise = position.y / toLight.y;
                            position -= toLight * rise;
                            points.push_back({base + position});
                            expected.push_back(distance + rise);
                        }
                    }
                    const std::vector<Result> results = f.Evaluate(points);
                    std::vector<double> means;
                    for (std::size_t i = 0; i < offsets.size(); ++i)
                    {
                        double mean = 0.0;
                        for (std::size_t row = 0; row < kRows; ++row)
                        {
                            const std::size_t point = i * kRows + row;
                            const double seen = static_cast<double>(results[point].visibility);
                            const double real =
                                std::clamp(expected[point] * std::tan(glm::radians(degrees)),
                                                           minRadius * shapes[0].texelSize, 24.0 * shapes[2].texelSize);
                            // The map knows where the edge is up to half a texel.
                            const double low = SunVisibilityReference::GetHalfPlane(offsets[i] - 0.5 * texel, real);
                            const double high = SunVisibilityReference::GetHalfPlane(offsets[i] + 0.5 * texel, real);
                            largest = std::max({largest, low - seen, seen - high});
                            mean += seen / kRows;
                            if (i > 0)
                            {
                                const double step = seen - static_cast<double>(results[point - kRows].visibility);
                                steepest = std::max(steepest, step / (offsets[i] - offsets[i - 1]) * radius);
                                back = std::max(back, -step);
                            }
                        }
                        means.push_back(mean);
                    }
                    const double width = FindCrossing(offsets, means, 0.9) - FindCrossing(offsets, means, 0.1);
                    narrowest = std::min(narrowest, width);
                    widest = std::max(widest, width);
                }
                // Of the disc: 0.5 +- 0.4 are at 0.6870 of its radius.
                const double exact = 2.0 * 0.6870 * radius;
                MESSAGE("Sun of ", degrees, " degrees, edge at ", distance, " m, radius ", radius / texel, " texels of map ",
                        map, ": error of at most ", largest, ", width from ", narrowest / exact, " to ", widest / exact,
                        " of the exact one, slope of at most ", steepest * 1.5707963, " times it, backwards ", back);
                CHECK(largest < 0.05);
                CHECK(narrowest > std::min(0.9 * exact, exact - 2.0 * texel));
                CHECK(widest < std::max(1.1 * exact, exact + 2.0 * texel));
            }
        }
    });
}

TEST_CASE("Shadow penumbra: boxes, a post and casters at two distances, against traced rays")
{
    RunValidated([](rhi::Device& device) {
        struct Box
        {
            glm::dvec3 center;
            glm::dvec3 halfSize;
        };
        struct Case
        {
            std::string name;
            std::vector<Box> boxes;
            double area; // Half of the side of the square of points, around the shadow of target.
            glm::dvec3 target;
        };
        const std::vector<Case> cases{
            {"A box on the ground", {{{0.0, 0.5, 0.0}, glm::dvec3(0.5)}}, 1.2, {0.0, 0.5, 0.0}},
            {"A post of 6 m", {{{0.0, 3.0, 0.0}, {0.06, 3.0, 0.06}}}, 0.6, {0.0, 5.7, 0.0}},
            {"A bar at 15 m", {{{0.0, 15.0, 0.0}, {0.2, 0.2, 5.0}}}, 0.6, {0.0, 15.0, 0.0}},
            {"The roof of a tower of 60 m", {{{0.0, 30.0, 0.0}, {4.0, 30.0, 4.0}}}, 1.6, {-3.68, 60.0, 1.56}},
            {"A chair in the penumbra of a tower",
             {{{0.0, 30.0, 0.0}, {4.0, 30.0, 4.0}}, {{-33.6, 0.25, -11.7}, {0.3, 0.02, 0.3}}, {{-33.4, 0.12, -11.9}, {0.03, 0.12, 0.03}}},
             1.6,
             {-3.68, 60.0, 1.56}},
        };
        const glm::dvec3 toLight = glm::normalize(glm::dvec3(0.45, 0.9, 0.2));
        for (const Case& test : cases)
        {
            PenumbraFixture f(device);
            f.SetSun(toLight).angularRadius = static_cast<float>(glm::radians(0.545));
            for (const Box& box : test.boxes)
            {
                f.AddBox(box.center, box.halfSize, 0.4);
            }
            const glm::dvec3 center = test.target - toLight * (test.target.y / toLight.y);
            f.scene.camera->position = center + glm::dvec3(0.5, 1.7, 1.0);
            std::mt19937 random(31);
            std::vector<Point> points;
            for (int i = 0; i < 6000; ++i)
            {
                points.push_back(
                    {center + glm::dvec3(GetRandom(random, -test.area, test.area), 0.0, GetRandom(random, -test.area, test.area))});
            }
            const std::vector<Result> results = f.Evaluate(points);
            double sum = 0.0;
            double largest = 0.0;
            std::uint32_t partial = 0;
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                const double exact =
                    SunVisibilityReference::Trace(f.triangles, points[i].position, toLight, glm::radians(0.545), 1024);
                const double error = std::abs(static_cast<double>(results[i].visibility) - exact);
                // Where one of the two is not all light or all shadow: the rest would hide the error.
                if (exact > 0.0 && exact < 1.0)
                {
                    ++partial;
                }
                sum += error;
                largest = std::max(largest, error);
            }
            MESSAGE(test.name, ": mean error ", sum / static_cast<double>(points.size()), ", ", sum / partial,
                    " for each point in the penumbra, at most ", largest, ", ", partial, " points in the penumbra");
            CHECK(partial > 30);
            CHECK(sum / static_cast<double>(points.size()) < 0.03);
        }
    });
}
