#include "Shadows/LocalShadowLayout.h"

#include "ShaderTypes/LocalShadowData.h"
#include "ShaderTypes/LocalShadowFaceData.h"
#include "Shadows/LocalShadowSettings.h"
#include "Shadows/ShadowFilterSettings.h"
#include "Shadows/ShadowTile.h"

#include <RealityRenderer/Scene/PunctualLightProxy.h>

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <random>

using namespace reality::renderer;
using reality::core::Aabb;

namespace
{

double GetRandom(std::mt19937& random, double low, double high)
{
    return low + (high - low) * (static_cast<double>(random()) / 4294967296.0);
}

PunctualLightProxy MakeSpot(double halfAngleDegrees)
{
    PunctualLightProxy light;
    light.type = PunctualLightType::Spot;
    light.direction = glm::vec3(glm::normalize(glm::dvec3(0.3, -0.8, 0.52)));
    light.outerAngle = static_cast<float>(glm::radians(halfAngleDegrees));
    return light;
}

struct Projection
{
    double z = 0.0; // Along the axis.
    glm::dvec2 texel{0.0};
    double depth = 0.0;
};

// As the shaders do it, from the data of the GPU.
Projection Project(const LocalShadowShape& shape, std::uint32_t face, const LocalShadowData& data,
                   const LocalShadowFaceData& faceData, const glm::dvec3& relative)
{
    const LightBasis basis = LocalShadowLayout::GetFaceBasis(shape, face);
    const glm::dvec3 fromLight = relative - glm::dvec3(data.position);
    Projection result;
    result.z = -glm::dot(basis.toLight, fromLight);
    result.texel = glm::dvec2(faceData.center)
        + glm::dvec2(glm::dot(basis.right, fromLight), -glm::dot(basis.up, fromLight))
            * (static_cast<double>(faceData.focal) / result.z);
    result.depth = data.depthScale / result.z + data.depthOffset;
    return result;
}

} // namespace

TEST_CASE("LocalShadowLayout: what is drawn and what is read are in the same texel, also far from the origin")
{
    const LocalShadowSettings settings;
    const ShadowFilterSettings filter;
    std::mt19937 random(5);
    for (const double far : {0.0, 100000.0})
    {
        for (const double angle : {0.0, 1.0, 45.0, 60.0, 61.0, 90.0}) // 0: a point light.
        {
            PunctualLightProxy light = angle > 0.0 ? MakeSpot(angle) : PunctualLightProxy{};
            const glm::dvec3 origin(far, 0.5 * far, -far);
            light.position = origin + glm::dvec3(3.0, 4.0, -5.0);
            light.sourceRadius = 0.03f;
            const LocalShadowShape shape = LocalShadowLayout::MakeShape(light, settings);
            CHECK(shape.faceCount == (angle == 0.0 ? 6 : (angle <= 60.0 ? 1 : 5)));
            CHECK(shape.nearPlane == 0.03f);
            const ShadowTile tile{0, 512, 1024, 512};
            const std::uint32_t border = LocalShadowLayout::GetBorder(shape, tile.side, settings, filter);
            const float focal = LocalShadowLayout::GetFocal(shape, tile.side, border);
            const LocalShadowData data = LocalShadowLayout::MakeData(shape, 0.03f, origin);
            const double margin = LocalShadowSettings{}.faceBlend + filter.GetReach();
            for (int i = 0; i < 2000; ++i)
            {
                const glm::dvec3 offset(GetRandom(random, -1.0, 1.0), GetRandom(random, -1.0, 1.0),
                                        GetRandom(random, -1.0, 1.0));
                const double distance = glm::length(offset);
                const bool isLit = distance > 0.01 && distance < 1.0
                    && (angle == 0.0
                        || glm::dot(offset, glm::dvec3(light.direction)) / distance > std::cos(light.outerAngle));
                if (!isLit)
                {
                    continue;
                }
                const glm::vec3 relative(light.position + offset * static_cast<double>(light.range) - origin);
                std::uint32_t faces = 0;
                for (std::uint32_t face = 0; face < shape.faceCount; ++face)
                {
                    const LocalShadowFaceData faceData = LocalShadowLayout::MakeFaceData(
                        shape, tile, tile.side, focal, 0, settings, filter, 1.0f);
                    const Projection read = Project(shape, face, data, faceData, glm::dvec3(relative));
                    const glm::dvec2 fromCenter = glm::abs(read.texel - glm::dvec2(faceData.center));
                    if (read.z <= shape.nearPlane || std::max(fromCenter.x, fromCenter.y) > 0.5 * tile.side - border)
                    {
                        continue;
                    }
                    ++faces;
                    const glm::mat4 matrix =
                        LocalShadowLayout::MakeViewProjection(shape, face, tile.side, focal, origin);
                    const glm::dvec4 clip(matrix * glm::vec4(relative, 1.0f));
                    const glm::dvec2 texel(tile.left + (clip.x / clip.w * 0.5 + 0.5) * tile.side,
                                           tile.top + (0.5 - clip.y / clip.w * 0.5) * tile.side);
                    CHECK(glm::length(texel - read.texel) < 0.01);
                    CHECK(clip.z / clip.w == doctest::Approx(read.depth).epsilon(1.0e-3));
                    CHECK(read.depth > 0.0);
                    CHECK(read.depth <= 1.0);
                    // The filters stay in the tile.
                    CHECK(std::max(fromCenter.x, fromCenter.y) + margin < 0.5 * tile.side);
                }
                CHECK(faces >= 1); // Some face sees it.
            }
        }
    }
}

TEST_CASE("LocalShadowLayout: two faces have the same depth in the edge between them")
{
    const LocalShadowShape shape = LocalShadowLayout::MakeShape(PunctualLightProxy{}, LocalShadowSettings{});
    for (std::uint32_t a = 0; a < shape.faceCount; ++a)
    {
        const LightBasis basis = LocalShadowLayout::GetFaceBasis(shape, a);
        CHECK(glm::length(glm::cross(basis.right, basis.up) - basis.toLight) < 1.0e-12);
        int neighbors = 0;
        for (std::uint32_t b = 0; b < shape.faceCount; ++b)
        {
            const LightBasis other = LocalShadowLayout::GetFaceBasis(shape, b);
            if (std::abs(glm::dot(basis.toLight, other.toLight)) < 0.5)
            {
                ++neighbors;
                const glm::dvec3 edge = -basis.toLight - other.toLight;
                CHECK(glm::dot(edge, -basis.toLight) == doctest::Approx(glm::dot(edge, -other.toLight)));
            }
        }
        CHECK(neighbors == 4);
    }
}

TEST_CASE("LocalShadowLayout: the rectangle of a box has all of it, and it is empty if the face does not see it")
{
    const LocalShadowSettings settings;
    const ShadowFilterSettings filter;
    std::mt19937 random(9);
    PunctualLightProxy light;
    light.position = {100.0, 2.0, 50.0};
    const LocalShadowShape shape = LocalShadowLayout::MakeShape(light, settings);
    const glm::dvec3 origin(98.0, 0.0, 47.0);
    const ShadowTile tile{0, 256, 0, 256};
    const float focal = LocalShadowLayout::GetFocal(shape, tile.side,
                                                    LocalShadowLayout::GetBorder(shape, tile.side, settings, filter));
    int found = 0;
    int small = 0;
    for (int i = 0; i < 3000; ++i)
    {
        const glm::dvec3 center = light.position - origin
            + glm::dvec3(GetRandom(random, -8.0, 8.0), GetRandom(random, -8.0, 8.0), GetRandom(random, -8.0, 8.0));
        const glm::dvec3 half(GetRandom(random, 0.01, 1.0), GetRandom(random, 0.01, 1.0), GetRandom(random, 0.01, 1.0));
        const Aabb box(glm::vec3(center - half), glm::vec3(center + half));
        for (std::uint32_t face = 0; face < shape.faceCount; ++face)
        {
            const TexelRect rect = LocalShadowLayout::FindRect(shape, face, tile, focal, box, origin);
            found += rect.IsEmpty() ? 0 : 1;
            small += !rect.IsEmpty() && rect != tile.GetRect() ? 1 : 0;
            const glm::mat4 matrix = LocalShadowLayout::MakeViewProjection(shape, face, tile.side, focal, origin);
            for (int point = 0; point < 10; ++point)
            {
                const glm::vec3 place(center + half * glm::dvec3(GetRandom(random, -1.0, 1.0), GetRandom(random, -1.0, 1.0),
                                                                 GetRandom(random, -1.0, 1.0)));
                const glm::vec4 clip = matrix * glm::vec4(place, 1.0f);
                if (clip.w <= shape.nearPlane || std::abs(clip.x) > clip.w || std::abs(clip.y) > clip.w
                    || glm::length(glm::dvec3(place) + origin - light.position) > light.range)
                {
                    continue;
                }
                const double x = tile.left + (clip.x / clip.w * 0.5 + 0.5) * tile.side;
                const double y = tile.top + (0.5 - clip.y / clip.w * 0.5) * tile.side;
                CHECK(x >= rect.left);
                CHECK(x <= rect.right);
                CHECK(y >= rect.top);
                CHECK(y <= rect.bottom);
            }
        }
    }
    CHECK(found > 1000);
    CHECK(small > 1000);
    const Aabb far(glm::vec3(20.0f), glm::vec3(21.0f));
    CHECK(LocalShadowLayout::FindRect(shape, 1, tile, focal, far, origin).IsEmpty()); // Out of the range.
}
