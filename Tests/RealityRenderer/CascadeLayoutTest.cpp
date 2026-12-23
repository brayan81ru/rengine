#include "ShaderTypes/ShadowCascadeData.h"
#include "Shadows/CascadeLayout.h"
#include "Shadows/LightBasis.h"

#include "../RealityRHI/Gpu/ScopedCVar.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

using namespace reality::renderer;

namespace
{

constexpr float kFilterRadius = 24.0f;

const std::vector<glm::vec3> kDirections{{0.0f, -1.0f, 0.0f}, {0.3f, -0.8f, -0.4f},   {-0.9f, -0.05f, 0.2f},
                                         {0.0f, 0.0f, -1.0f}, {0.01f, 0.99f, -0.02f}, {0.0f, 1.0f, 0.0f}};

const std::vector<glm::dvec3> kOrigins{{0.0, 0.0, 0.0}, {1.0e5, -3.0, 1.0e5}, {-1.0e5, 1.0e3, 7.0e4}};

} // namespace

TEST_CASE("LightBasis: orthonormal, right-handed and continuous")
{
    std::mt19937 random(1);
    std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
    std::vector<glm::vec3> directions = kDirections;
    for (int i = 0; i < 1000; ++i)
    {
        directions.emplace_back(unit(random), unit(random), unit(random));
    }
    // Next to the nadir, where the usual formulas lose their precision.
    for (float offset = 1.0e-1f; offset > 1.0e-30f; offset *= 0.1f)
    {
        directions.emplace_back(offset, 1.0f, -0.3f * offset);
    }
    for (const glm::vec3& given : directions)
    {
        const glm::vec3 direction = glm::normalize(given);
        CAPTURE(direction.x);
        CAPTURE(direction.y);
        const LightBasis basis = LightBasis::FromDirection(direction);
        CHECK(glm::length(basis.toLight + glm::dvec3(direction)) < 1.0e-6);
        CHECK(std::abs(glm::length(basis.toLight) - 1.0) < 1.0e-12);
        CHECK(std::abs(glm::length(basis.right) - 1.0) < 1.0e-12);
        CHECK(glm::length(glm::cross(basis.right, basis.up) - basis.toLight) < 1.0e-12);
    }
    CHECK(LightBasis::FromDirection({0.0f, -1.0f, 0.0f}) == LightBasis{});
    CHECK(LightBasis::FromDirection(glm::vec3(0.0f)) == LightBasis{});
    CHECK(LightBasis::FromDirection(glm::vec3(std::numeric_limits<float>::quiet_NaN())) == LightBasis{});

    // A day, through the zenith and both horizons.
    LightBasis previous;
    for (int i = 0; i <= 2000; ++i)
    {
        const float angle = -1.7f + 0.0017f * static_cast<float>(i);
        const LightBasis basis = LightBasis::FromDirection({std::sin(angle), -std::cos(angle), 0.05f});
        if (i > 0)
        {
            CHECK(glm::length(basis.right - previous.right) < 0.01);
            CHECK(glm::length(basis.up - previous.up) < 0.01);
        }
        previous = basis;
    }
}

TEST_CASE("CascadeLayout: the shapes")
{
    CascadeSettings settings;
    CascadeLayout::Shapes shapes = CascadeLayout::MakeShapes(settings, kFilterRadius);
    CHECK(shapes[0].radius == doctest::Approx(8.0));
    CHECK(shapes[1].radius == doctest::Approx(23.392));
    CHECK(shapes[2].radius == doctest::Approx(68.399));
    CHECK(shapes[3].radius == 200.0);
    CHECK(shapes[0].texelSize == doctest::Approx(0.00904).epsilon(0.001));
    CHECK(shapes[3].texelSize == doctest::Approx(0.22590).epsilon(0.001));

    settings.count = 1;
    CHECK(CascadeLayout::MakeShapes(settings, kFilterRadius)[0].radius == 200.0);

    settings.count = 4;
    for (const std::uint32_t resolution : {1024u, 2048u, 4096u, 8192u})
    {
        for (const float guard : {0.02f, 0.125f, 0.5f})
        {
            settings.resolution = resolution;
            settings.guard = guard;
            shapes = CascadeLayout::MakeShapes(settings, kFilterRadius);
            for (const CascadeShape& shape : shapes)
            {
                CHECK(shape.guard >= shape.texelSize * CascadeLayout::kSnapTexels * 0.999999);
                CHECK(shape.guard >= shape.radius * static_cast<double>(guard) * 0.999999);
                CHECK(shape.texelSize == doctest::Approx(2.0 * shape.halfExtent / resolution).epsilon(1.0e-12));
                CHECK((shape.halfExtent - shape.radius - shape.guard) / shape.texelSize == doctest::Approx(28.0));
            }
        }
    }
}

TEST_CASE("CascadeLayout: the sphere always fits, with its border")
{
    const CascadeSettings settings;
    const CascadeLayout::Shapes shapes = CascadeLayout::MakeShapes(settings, kFilterRadius);
    std::mt19937 random(2);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    for (const glm::vec3& direction : kDirections)
    {
        const LightBasis basis = LightBasis::FromDirection(direction);
        for (const glm::dvec3& origin : kOrigins)
        {
            for (const CascadeShape& shape : shapes)
            {
                const glm::dvec3 placed = origin + glm::dvec3(unit(random), unit(random), unit(random)) * 50.0;
                const CascadePlacement placement = CascadeLayout::Place(basis, shape, placed);
                CHECK(CascadeLayout::GetGuardUse(basis, shape, placement, placed) <= 0.500001);
                // The camera moves to the end of the guard, and the map stays.
                const glm::dvec3 axis = glm::normalize(glm::dvec3(unit(random), unit(random), unit(random)));
                const double use = CascadeLayout::GetGuardUse(basis, shape, placement, placed + axis * shape.guard);
                CHECK(use > 0.0);
                glm::dvec3 camera = placed;
                for (double step = shape.guard; step > shape.guard * 1.0e-6; step *= 0.5)
                {
                    if (CascadeLayout::GetGuardUse(basis, shape, placement, camera + axis * step) <= 1.0)
                    {
                        camera += axis * step;
                    }
                }
                const glm::mat4 matrix =
                    CascadeLayout::MakeViewProjection(basis, shape, placement, settings.casterDistance, camera);
                const float border = 1.0f - 2.0f * 28.0f / static_cast<float>(settings.resolution);
                for (int i = 0; i < 50; ++i)
                {
                    const glm::dvec3 point =
                        glm::normalize(glm::dvec3(unit(random), unit(random), unit(random))) * shape.radius;
                    const glm::vec4 clip = matrix * glm::vec4(glm::vec3(point), 1.0f);
                    CHECK(clip.w == 1.0f);
                    CHECK(std::abs(clip.x) <= border + 1.0e-4f);
                    CHECK(std::abs(clip.y) <= border + 1.0e-4f);
                    CHECK(clip.z >= 0.0f);
                    const glm::vec4 caster =
                        matrix * glm::vec4(glm::vec3(point + basis.toLight * double{settings.casterDistance}), 1.0f);
                    CHECK(caster.z <= 1.0f);
                    CHECK(caster.z > clip.z); // Reversed.
                }
            }
        }
    }
}

TEST_CASE("CascadeLayout: the matrix that draws and the data that reads are the same transform")
{
    const CascadeSettings settings;
    const CascadeLayout::Shapes shapes = CascadeLayout::MakeShapes(settings, kFilterRadius);
    std::mt19937 random(3);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    for (const glm::vec3& direction : kDirections)
    {
        const LightBasis basis = LightBasis::FromDirection(direction);
        for (const glm::dvec3& origin : kOrigins)
        {
            for (std::uint32_t i = 0; i < settings.count; ++i)
            {
                const CascadePlacement placement = CascadeLayout::Place(basis, shapes[i], origin);
                const glm::mat4 matrix = CascadeLayout::MakeViewProjection(basis, shapes[i], placement,
                                                                           settings.casterDistance, origin);
                const ShadowCascadeData data =
                    CascadeLayout::MakeData(basis, shapes[i], placement, settings.casterDistance, origin, i + 4);
                CHECK(data.slice == i + 4);
                CHECK(data.radius == static_cast<float>(shapes[i].radius));
                const auto resolution = static_cast<double>(settings.resolution);
                for (int j = 0; j < 50; ++j)
                {
                    const glm::vec3 point(glm::dvec3(unit(random), unit(random), unit(random)) * shapes[i].radius);
                    const glm::vec4 clip = matrix * glm::vec4(point, 1.0f);
                    const glm::vec3 p(glm::dot(glm::vec3(basis.right), point), glm::dot(glm::vec3(basis.up), point),
                                      glm::dot(glm::vec3(basis.toLight), point));
                    const double x = (p.x - data.center.x) / data.texelSize + 0.5 * resolution;
                    const double y = (data.center.y - p.y) / data.texelSize + 0.5 * resolution;
                    const double depth = p.z * data.depthScale + data.depthOffset;
                    CHECK(std::abs(x - (clip.x * 0.5 + 0.5) * resolution) < 1.0e-3);
                    CHECK(std::abs(y - (0.5 - clip.y * 0.5) * resolution) < 1.0e-3);
                    CHECK(std::abs(depth - clip.z) < 1.0e-6);
                }
            }
        }
    }
}

TEST_CASE("CascadeLayout: a point of the world keeps its place in the texel while the camera moves")
{
    const CascadeSettings settings;
    const CascadeLayout::Shapes shapes = CascadeLayout::MakeShapes(settings, kFilterRadius);
    const glm::dvec3 offset(1.3, -0.7, 2.1); // From the start of the camera.
    for (const glm::vec3& direction : kDirections)
    {
        const LightBasis basis = LightBasis::FromDirection(direction);
        for (const glm::dvec3& origin : kOrigins)
        {
            for (std::uint32_t i = 0; i < settings.count; ++i)
            {
                CAPTURE(i);
                const double resolution = settings.resolution;
                glm::dvec2 first(0.0);
                double worst = 0.0;
                std::uint32_t moves = 0;
                CascadePlacement previous;
                for (int frame = 0; frame < 2000; ++frame)
                {
                    const glm::dvec3 camera = origin
                        + glm::normalize(glm::dvec3(1.0, 0.1, -0.6)) * (shapes[i].texelSize * frame / 7.0);
                    const CascadePlacement placement = CascadeLayout::Place(basis, shapes[i], camera);
                    const ShadowCascadeData data = CascadeLayout::MakeData(basis, shapes[i], placement,
                                                                           settings.casterDistance, camera, 0);
                    const glm::dvec3 p = basis.Transform(glm::dvec3(glm::vec3(origin + offset - camera)));
                    glm::dvec2 texel((p.x - double{data.center.x}) / double{data.texelSize} + 0.5 * resolution,
                                     (double{data.center.y} - p.y) / double{data.texelSize} + 0.5 * resolution);
                    // Also modulo the step.
                    texel /= double{CascadeLayout::kSnapTexels};
                    texel -= glm::floor(texel);
                    if (frame == 0)
                    {
                        first = texel;
                    }
                    else
                    {
                        moves += placement != previous ? 1u : 0u;
                    }
                    const glm::dvec2 change = glm::abs(texel - first);
                    worst = std::max({worst, std::min(change.x, 1.0 - change.x), std::min(change.y, 1.0 - change.y)});
                    previous = placement;
                }
                CHECK(worst * CascadeLayout::kSnapTexels < 1.0 / 256.0);
                CHECK(moves > 5);
                CHECK(moves < 80);
            }
        }
    }
}

TEST_CASE("CascadeSettings: CVars are limited")
{
    CHECK(CascadeSettings::FromCVars(16384) == CascadeSettings{});
    ScopedCVar resolution("r.Shadows.CSM.Resolution", std::int32_t{5000});
    ScopedCVar count("r.Shadows.CSM.Count", std::int32_t{9});
    ScopedCVar distance("r.Shadows.CSM.Distance", 20.0f);
    const ScopedCVar first("r.Shadows.CSM.FirstDistance", 50.0f);
    CascadeSettings settings = CascadeSettings::FromCVars(16384);
    CHECK(settings.resolution == 4096);
    CHECK(settings.count == 4);
    CHECK(settings.firstDistance == 20.0f);
    resolution.Set(std::int32_t{-5});
    count.Set(std::int32_t{0});
    distance.Set(1.0e9f);
    settings = CascadeSettings::FromCVars(16384);
    CHECK(settings.resolution == 1024);
    CHECK(settings.count == 1);
    CHECK(settings.distance == 5000.0f);
    resolution.Set(std::int32_t{1 << 20});
    CHECK(CascadeSettings::FromCVars(16384).resolution == 8192);
    CHECK(CascadeSettings::FromCVars(4096).resolution == 4096);
}
