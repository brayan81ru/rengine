// The shadow of the Sun at points of the world, against what it has to be: which depth the maps have, and that nothing
// shades itself, no light leaks and shadows start where things touch. See docs/architecture/shadows.md.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "ShadowFixture.h"

#include "Shadows/CascadeLayout.h"
#include "Shadows/CascadeSettings.h"
#include "Shadows/ShadowBiasSettings.h"
#include "Shadows/ShadowFilterSettings.h"

#include <RealityCore/Assets/MeshView.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/DeviceFeature.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numbers>
#include <random>
#include <vector>

using namespace reality;
using core::AssetId;
using core::MaterialBlendMode;
using renderer::CascadeSettings;
using Point = ShadowFixture::Point;
using Result = ShadowFixture::Result;

namespace
{

double GetRandom(std::mt19937& random, double low, double high)
{
    return low + (high - low) * (static_cast<double>(random()) / 4294967296.0);
}

double GetTexelSize(std::size_t cascade)
{
    const CascadeSettings settings = CascadeSettings::FromCVars(CascadeSettings::kMaxResolution);
    return renderer::CascadeLayout::MakeShapes(settings, renderer::ShadowFilterSettings::FromCVars().GetReach())[cascade]
        .texelSize;
}

glm::dvec3 FromAngles(double angleFromUp, double azimuth)
{
    return {std::sin(angleFromUp) * std::cos(azimuth), std::cos(angleFromUp), std::sin(angleFromUp) * std::sin(azimuth)};
}

// Points of the ground that use each cascade, in its middle and in the transitions.
std::vector<Point> MakeGroundPoints(std::mt19937& random, int count)
{
    std::vector<Point> points;
    for (int i = 0; i < count; ++i)
    {
        const double distance = 0.5 * std::pow(380.0, GetRandom(random, 0.0, 1.0)); // Up to 190 m.
        const double angle = GetRandom(random, 0.0, 2.0 * std::numbers::pi);
        points.push_back({{distance * std::cos(angle), 0.0, distance * std::sin(angle)}});
    }
    return points;
}

float GetLowest(const std::vector<Result>& results)
{
    float lowest = 1.0f;
    for (const Result& result : results)
    {
        lowest = std::min(lowest, result.visibility);
    }
    return lowest;
}

float GetHighest(const std::vector<Result>& results)
{
    float highest = 0.0f;
    for (const Result& result : results)
    {
        highest = std::max(highest, result.visibility);
    }
    return highest;
}

} // namespace

TEST_CASE("Shadows: a texel has the distance to what is nearest to the light, in every cascade")
{
    RunValidated([](rhi::Device& device) {
        ShadowFixture f(device);
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        f.AddGround(f.AddMesh("Quad", MeshSource::Quad()), material, 300.0);
        const AssetId box = f.AddMesh("Box", MeshSource::Box());
        f.SetSun({0.0, 1.0, 0.0});
        std::vector<Point> points;
        for (const double x : {2.0, 15.0, 45.0, 150.0})
        {
            f.AddStatic(box, material, {x, 5.0, 0.0});
            points.push_back({{x + 0.3, 0.0, 0.2}});
            points.push_back({{x + 0.3, 0.0, 5.0}});
        }
        for (const bool isMovable : {false, true})
        {
            for (renderer::MeshProxy& mesh : f.scene.meshes)
            {
                mesh.isMovable = isMovable;
            }
            const std::vector<Result> results = f.Evaluate(points);
            for (std::size_t i = 0; i < results.size(); ++i)
            {
                CAPTURE(i);
                CHECK(results[i].cascade == i / 2);
                CHECK(results[i].casterDistance == doctest::Approx(i % 2 == 0 ? 6.0 : 0.0).epsilon(0.0002));
                CHECK(results[i].visibility == (i % 2 == 0 ? 0.0f : 1.0f));
            }
            CHECK(f.GetStats().staticCascades == 4);
            CHECK(f.GetStats().movableCascades == (isMovable ? 4 : 0));
        }
        f.Evaluate(points);
        CHECK(f.GetStats().staticCascades == 0);
        CHECK(f.GetStats().movableCascades == 4);
    });
}

TEST_CASE("Shadows: only what casts them, and the holes of Masked let the light through")
{
    RunValidated([](rhi::Device& device) {
        ShadowFixture f(device);
        const AssetId opaque = f.AddMaterial("Opaque", MaterialBuilder());
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        f.AddGround(quad, opaque, 50.0);
        f.SetSun({0.0, 1.0, 0.0});
        const std::array<std::array<std::uint8_t, 4>, 2> texels{{{255, 255, 255, 255}, {255, 255, 255, 0}}};
        const AssetId texture = f.AddTexture("Half", 2, 1, texels);
        const AssetId masked = f.AddMaterial(
            "Masked", MaterialBuilder().Blend(MaterialBlendMode::Masked).Texture("BaseColorTexture", texture));
        const AssetId blend = f.AddMaterial("Blend", MaterialBuilder().Blend(MaterialBlendMode::Blend));
        f.AddGround(quad, opaque, 0.5, {-3.0, 1.0, 0.0});
        f.AddGround(quad, masked, 0.5, {-1.0, 1.0, 0.0});
        f.AddGround(quad, blend, 0.5, {1.0, 1.0, 0.0});
        f.AddGround(quad, opaque, 0.5, {3.0, 1.0, 0.0}).isCastingShadows = false;
        // The side that the light does not see, and mirrored: both block it all the same.
        f.AddGround(quad, opaque, 0.5, {-3.0, 1.0, 2.0}).world.m_rotation =
            glm::angleAxis(0.5 * std::numbers::pi, glm::dvec3(1.0, 0.0, 0.0));
        f.AddGround(quad, opaque, 0.5, {-1.0, 1.0, 2.0}).world.m_scale.x = -0.5;
        const std::array<Point, 7> points{Point{{-3.0, 0.0, 0.0}}, Point{{-1.25, 0.0, 0.0}}, Point{{-0.75, 0.0, 0.0}},
                                          Point{{1.0, 0.0, 0.0}},  Point{{3.0, 0.0, 0.0}},   Point{{-3.0, 0.0, 2.0}},
                                          Point{{-1.0, 0.0, 2.0}}};
        const std::array<float, 7> expected{0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f};
        const auto check = [&] {
            const std::vector<Result> results = f.Evaluate(points);
            for (std::size_t i = 0; i < results.size(); ++i)
            {
                CAPTURE(i);
                CHECK(results[i].visibility == expected[i]);
            }
        };
        check();
        for (renderer::MeshProxy& mesh : f.scene.meshes)
        {
            mesh.isMovable = true;
        }
        check();

        // A light that casts none, or shadows that are off.
        f.scene.directionalLights[0].isCastingShadows = false;
        CHECK(GetLowest(f.Evaluate(points)) == 1.0f);
        f.scene.directionalLights[0].isCastingShadows = true;
        {
            const ScopedCVar enabled("r.Shadows.Enabled", false);
            CHECK(GetLowest(f.Evaluate(points)) == 1.0f);
        }
        check();
    });
}

TEST_CASE("Shadows: the clusters give the same maps with mesh shaders and with the index buffer")
{
    std::ifstream file(std::filesystem::path(REALITY_CLUSTER_MESH_DIR) / "Sphere.rmesh", std::ios::binary);
    const std::vector<char> characters((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (characters.empty())
    {
        MESSAGE("Skipped: this build has no cooked meshes (REALITY_BUILD_COOKER)");
        return;
    }
    RunValidated([&](rhi::Device& device) {
        ShadowFixture f(device);
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        f.AddGround(f.AddMesh("Quad", MeshSource::Quad()), material, 300.0);
        const auto bytes = std::as_bytes(std::span(characters));
        const AssetId sphere = f.AddMesh("Clusters", std::vector<std::byte>(bytes.begin(), bytes.end()));
        f.SetSun({0.3, 1.0, 0.2});
        for (const double x : {3.0, 15.0, 45.0, 150.0})
        {
            renderer::MeshProxy& mesh = f.AddStatic(sphere, material, {x, 5.0, 0.0});
            mesh.localBounds = core::Aabb(glm::vec3(-8.0f), glm::vec3(8.0f));
            f.scene.materials.push_back(material);
            mesh.materialCount = 2;
        }
        std::mt19937 random(94);
        std::vector<Point> points;
        for (int i = 0; i < 8000; ++i)
        {
            const std::array<double, 4> centers{3.0, 15.0, 45.0, 150.0};
            points.push_back({{centers[static_cast<std::size_t>(i % 4)] + GetRandom(random, -5.0, 3.0), 0.0,
                               GetRandom(random, -4.0, 4.0)}});
        }
        const auto evaluate = [&](bool isMeshShader, bool isEnabled) {
            const ScopedCVar enabled("r.Meshlets.Enabled", isEnabled);
            const ScopedCVar meshShaders("r.Meshlets.MeshShaders", isMeshShader);
            f.shadows->Invalidate();
            return f.Evaluate(points);
        };
        const std::vector<Result> indexed = evaluate(false, true);
        CHECK(GetLowest(indexed) == 0.0f);
        CHECK(GetHighest(indexed) == 1.0f);
        const std::vector<Result> lods = evaluate(false, false);
        std::uint32_t different = 0;
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            different += std::abs(indexed[i].visibility - lods[i].visibility) > 0.5f ? 1u : 0u;
        }
        CHECK(different < 80); // Only edges, by the error that both may have: 1 %.

        if (!device.GetCaps().Has(rhi::DeviceFeature::MeshShader))
        {
            MESSAGE("Without mesh shaders there is nothing to compare");
            return;
        }
        const std::vector<Result> meshShaders = evaluate(true, true);
        std::uint32_t wrong = 0;
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            wrong += meshShaders[i].visibility != indexed[i].visibility
                    || meshShaders[i].casterDistance != indexed[i].casterDistance
                ? 1u
                : 0u;
        }
        CHECK(wrong == 0);
    });
}

TEST_CASE("Shadows: a plane never shades itself, whatever its angle with the light")
{
    RunValidated([](rhi::Device& device) {
        ShadowFixture f(device);
        f.AddGround(f.AddMesh("Quad", MeshSource::Quad()), f.AddMaterial("Opaque", MaterialBuilder()), 300.0);
        f.scene.camera->position = {0.0, 1.7, 0.0};
        std::mt19937 random(87);
        const std::vector<Point> points = MakeGroundPoints(random, 20000);
        for (const std::int32_t resolution : {1024, 2048})
        {
            const ScopedCVar size("r.Shadows.CSM.Resolution", resolution);
            for (const double degrees : {0.0, 5.0, 20.0, 45.0, 60.0, 75.0, 80.0, 83.0, 85.0, 86.0, 87.0})
            {
                CAPTURE(degrees);
                f.SetSun(FromAngles(glm::radians(degrees), 0.7));
                const std::vector<Result> results = f.Evaluate(points);
                std::array<float, 4> lowest{1.0f, 1.0f, 1.0f, 1.0f};
                for (const Result& result : results)
                {
                    lowest[result.cascade] = std::min(lowest[result.cascade], result.visibility);
                }
                CHECK(lowest == std::array<float, 4>{1.0f, 1.0f, 1.0f, 1.0f});
            }
            // From below there is no light.
            f.SetSun({0.5, -1.0, 0.0});
            const std::vector<Result> below = f.Evaluate(points);
            for (const Result& result : below)
            {
                if (result.cascade < 3)
                {
                    CHECK(result.visibility == 0.0f);
                }
            }
        }
    });
}

TEST_CASE("Shadows: a sphere never shades its lit side, with few triangles or many")
{
    RunValidated([](rhi::Device& device) {
        ShadowFixture f(device);
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        std::mt19937 random(9);
        std::vector<Point> points;
        std::uint32_t rows = 6;
        for (const double x : {3.0, 15.0, 45.0, 150.0})
        {
            for (const double z : {-3.0, 3.0})
            {
                const MeshSource sphere = MeshSource::Sphere(rows);
                const glm::dvec3 center(x, 2.0, z);
                f.AddStatic(f.AddMesh("Sphere" + std::to_string(rows), sphere), material, center);
                for (int i = 0; i < 4000; ++i)
                {
                    const std::size_t triangle = random() % (sphere.indices.size() / 3) * 3;
                    std::array<glm::dvec3, 3> corners;
                    for (std::size_t corner = 0; corner < 3; ++corner)
                    {
                        corners[corner] = glm::dvec3(sphere.vertices[sphere.indices[triangle + corner]].position);
                    }
                    const glm::dvec3 cross = glm::cross(corners[1] - corners[0], corners[2] - corners[0]);
                    if (glm::length(cross) < 1.0e-9)
                    {
                        continue; // At the poles.
                    }
                    double u = GetRandom(random, 0.0, 1.0);
                    double v = GetRandom(random, 0.0, 1.0);
                    if (u + v > 1.0)
                    {
                        u = 1.0 - u;
                        v = 1.0 - v;
                    }
                    points.push_back({center + corners[0] + (corners[1] - corners[0]) * u + (corners[2] - corners[0]) * v,
                                      glm::vec3(glm::normalize(cross))});
                }
                rows = rows * 3 / 2 + 1;
            }
        }
        const double cosine = renderer::ShadowBiasSettings::FromCVars().grazingCosine;
        for (const double degrees : {0.0, 35.0, 70.0})
        {
            const glm::dvec3 toLight = FromAngles(glm::radians(degrees), 1.9);
            f.SetSun(toLight);
            const std::vector<Result> results = f.Evaluate(points);
            std::array<std::uint32_t, 4> acne{};
            std::uint32_t lit = 0;
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                if (glm::dot(glm::dvec3(points[i].normal), toLight) > cosine + 1.0e-4)
                {
                    ++lit;
                    acne[results[i].cascade] += results[i].visibility < 1.0f ? 1u : 0u;
                }
                else if (glm::dot(glm::dvec3(points[i].normal), toLight) < 0.0 && results[i].cascade < 3)
                {
                    CHECK(results[i].visibility == 0.0f);
                }
            }
            CAPTURE(degrees);
            CHECK(lit > 10000);
            CHECK(acne == std::array<std::uint32_t, 4>{});
        }
    });
}

TEST_CASE("Shadows: the shadow of a box starts where it touches the ground")
{
    RunValidated([](rhi::Device& device) {
        ShadowFixture f(device);
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        f.AddGround(f.AddMesh("Quad", MeshSource::Quad()), material, 300.0);
        const AssetId box = f.AddMesh("Box", MeshSource::Box());
        const std::array<double, 4> centers{0.0, 15.0, 45.0, 140.0};
        for (const double z : centers)
        {
            f.AddStatic(box, material, {0.0, 2.0, z}, glm::dvec3(2.0));
        }
        for (const double degrees : {20.0, 45.0, 60.0, 75.0})
        {
            f.SetSun(FromAngles(glm::radians(degrees), 0.0));
            constexpr int kSteps = 200;
            std::vector<Point> points;
            for (std::size_t cascade = 0; cascade < centers.size(); ++cascade)
            {
                for (int i = 0; i < kSteps; ++i)
                {
                    // Away from the light, from the bottom edge of the box: a twentieth of a texel each one.
                    points.push_back({{-2.0 - (i + 0.5) * 0.05 * GetTexelSize(cascade), 0.0, centers[cascade] + 0.37}});
                }
            }
            const std::vector<Result> results = f.Evaluate(points);
            for (std::size_t cascade = 0; cascade < centers.size(); ++cascade)
            {
                const auto first = results.begin() + static_cast<std::ptrdiff_t>(cascade * kSteps);
                CHECK(first->cascade == cascade);
                const auto shaded =
                    std::find_if(first, first + kSteps, [](const Result& result) { return result.visibility <= 0.5f; });
                const auto lit = static_cast<double>(shaded - first);
                const double gap = lit * 0.05;
                MESSAGE("Light at ", degrees, " degrees, cascade ", cascade, ": the shadow starts at ", gap,
                        " texels, ", gap * GetTexelSize(cascade) * 1000.0, " mm");
                CHECK(gap < 2.0);
            }
        }
    });
}

TEST_CASE("Shadows: no light gets into a closed room, whose walls have only one side")
{
    RunValidated([](rhi::Device& device) {
        ShadowFixture f(device);
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        f.AddGround(quad, material, 100.0);
        // The faces look inwards, as in a room that is only seen from inside, or outwards.
        constexpr double kHalf = 3.0;
        const glm::dvec3 center(1.0, kHalf, 0.5);
        f.scene.camera->position = center; // All of it is in the first cascade.
        std::vector<std::size_t> walls;
        std::vector<glm::dquat> rotations;
        for (int side = 0; side < 5; ++side)
        {
            const double angle = side * 0.5 * std::numbers::pi;
            const glm::dquat rotation = side < 4 ? glm::angleAxis(angle, glm::dvec3(0.0, 1.0, 0.0))
                                                 : glm::angleAxis(-0.5 * std::numbers::pi, glm::dvec3(1.0, 0.0, 0.0));
            walls.push_back(f.scene.meshes.size());
            rotations.push_back(rotation);
            f.AddStatic(quad, material, center + rotation * glm::dvec3(0.0, 0.0, kHalf), glm::dvec3(kHalf, kHalf, 1.0),
                        rotation);
        }
        std::mt19937 random(5);
        for (const int option : {0, 1, 2, 3, 4, 5})
        {
            const bool isInwards = option % 2 == 1;
            const ScopedCVar filter("r.Shadows.Filter", std::int32_t{option / 2});
            for (std::size_t i = 0; i < walls.size(); ++i)
            {
                f.scene.meshes[walls[i]].world.m_rotation = isInwards
                    ? rotations[i] * glm::angleAxis(std::numbers::pi, glm::dvec3(0.0, 1.0, 0.0))
                    : rotations[i];
            }
            for (const double degrees : {0.0, 20.0, 48.0, 75.0})
            {
                const glm::dvec3 toLight = FromAngles(glm::radians(degrees), 0.9);
                f.SetSun(toLight);
                // On the floor and on the walls, up to each distance of the edges, in texels of the map as the light
                // sees that surface. These walls have no thickness: nearer than the footprint of the filter, what is
                // outside of them is seen, and nothing can tell. The first number is how much, to compare.
                for (const double margin : {0.0, 4.0})
                {
                    std::vector<Point> points;
                    for (int i = 0; i < 20000; ++i)
                    {
                        const bool isFloor = i % 2 == 0;
                        const glm::dquat& rotation = rotations[static_cast<std::size_t>(i / 2 % 4)];
                        const glm::dvec3 normal =
                            isFloor ? glm::dvec3(0.0, 1.0, 0.0) : rotation * glm::dvec3(0.0, 0.0, -1.0);
                        const double cosine = glm::dot(normal, toLight);
                        if (cosine < 0.01)
                        {
                            continue; // It is dark without any shadow.
                        }
                        const double edge = kHalf - margin * GetTexelSize(0) / cosine;
                        const double u = GetRandom(random, -edge, edge);
                        const double v = GetRandom(random, -edge, edge);
                        points.push_back({center
                                              + (isFloor ? glm::dvec3(u, -kHalf, v)
                                                         : rotation * glm::dvec3(u, v, kHalf)),
                                          glm::vec3(normal)});
                    }
                    const std::vector<Result> results = f.Evaluate(points);
                    std::uint32_t leaks = 0;
                    for (const Result& result : results)
                    {
                        leaks += result.visibility > 0.0f ? 1u : 0u;
                    }
                    MESSAGE("Filter ", option / 2, ", light at ", degrees, " degrees, ", margin, " texels from the edges: ", leaks,
                            " points of ", results.size(), " with light");
                    if (margin > 0.0)
                    {
                        CHECK(leaks == 0);
                    }
                }
            }
        }
    });
}

TEST_CASE("Shadows: no light gets into a room with walls of 10 cm, not even at the edges")
{
    RunValidated([](rhi::Device& device) {
        ShadowFixture f(device);
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        f.AddGround(f.AddMesh("Quad", MeshSource::Quad()), material, 100.0);
        const AssetId box = f.AddMesh("Box", MeshSource::Box());
        constexpr double kHalf = 3.0;
        constexpr double kThickness = 0.05; // Half of it.
        const glm::dvec3 center(1.0, kHalf, 0.5);
        f.scene.camera->position = center; // All of it is in the first cascade.
        for (const double side : {-1.0, 1.0})
        {
            f.AddStatic(box, material, center + glm::dvec3(side * (kHalf + kThickness), 0.0, 0.0),
                        {kThickness, kHalf, kHalf + 2.0 * kThickness});
            f.AddStatic(box, material, center + glm::dvec3(0.0, 0.0, side * (kHalf + kThickness)),
                        {kHalf + 2.0 * kThickness, kHalf, kThickness});
        }
        f.AddStatic(box, material, center + glm::dvec3(0.0, kHalf + kThickness, 0.0),
                    {kHalf + 2.0 * kThickness, kThickness, kHalf + 2.0 * kThickness});
        std::mt19937 random(6);
        std::vector<Point> points;
        for (int i = 0; i < 40000; ++i)
        {
            const double u = GetRandom(random, -kHalf, kHalf);
            const double v = GetRandom(random, -kHalf, kHalf);
            const double side = i % 4 < 2 ? -1.0 : 1.0;
            if (i % 2 == 0)
            {
                points.push_back({center + glm::dvec3(u, -kHalf, v)});
            }
            else if (i % 8 < 4)
            {
                points.push_back({center + glm::dvec3(side * kHalf, u, v), glm::vec3(-side, 0.0, 0.0)});
            }
            else
            {
                points.push_back({center + glm::dvec3(u, v, side * kHalf), glm::vec3(0.0, 0.0, -side)});
            }
        }
        // Texels that a filter reads around the point, with the bias.
        constexpr double kFootprint = 2.5;
        for (const renderer::ShadowFilter filter :
             {renderer::ShadowFilter::Hard, renderer::ShadowFilter::Pcf, renderer::ShadowFilter::Pcss})
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", static_cast<std::int32_t>(filter));
            const double reach = kFootprint * GetTexelSize(0);
            for (const double degrees : {0.0, 20.0, 48.0, 75.0, 86.0})
            {
                CAPTURE(degrees);
                const glm::dvec3 toLight = FromAngles(glm::radians(degrees), 0.9);
                f.SetSun(toLight);
                const std::vector<Result> results = f.Evaluate(points);
                std::uint32_t leaks = 0;
                std::uint32_t inEdges = 0;
                float brightest = 0.0f;
                for (std::size_t i = 0; i < points.size(); ++i)
                {
                    // Where the light grazes a surface its plane goes up many texels for each one, 14 at 4 degrees. If it
                    // goes up more than what a wall measures, next to an edge it is over the other side of that wall.
                    const double cosine = std::max(glm::dot(glm::dvec3(points[i].normal), toLight), 0.01);
                    const double rise = reach * std::sqrt(1.0 - cosine * cosine) / cosine;
                    const glm::dvec3 distance = glm::dvec3(kHalf) - glm::abs(points[i].position - center);
                    const double second = std::max(std::min(distance.x, distance.y),
                                                   std::min(std::max(distance.x, distance.y), distance.z));
                    const bool isEdge = rise > 2.0 * kThickness && second < reach / cosine;
                    const bool isLit = results[i].visibility > 1.0f / 255.0f;
                    leaks += isLit && !isEdge ? 1u : 0u;
                    inEdges += isLit && isEdge ? 1u : 0u;
                    brightest = std::max(brightest, results[i].visibility);
                }
                MESSAGE("Filter ", static_cast<int>(filter), ", light at ", degrees, " degrees: ", inEdges, " points of ",
                        points.size(), " with light next to the edges, of at most ", brightest);
                CHECK(leaks == 0);
            }
        }
    });
}
