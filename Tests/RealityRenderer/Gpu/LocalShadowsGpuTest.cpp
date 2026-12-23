// The shadows of point and spot lights at points of the world, against the exact ones. See docs/architecture/shadows.md.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "../PunctualVisibilityReference.h"
#include "LocalShadowFixture.h"

#include "Shadows/ShadowTextureFactory.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

using namespace reality;
using core::AssetId;
using Point = LocalShadowFixture::LocalPoint;
using Result = LocalShadowFixture::LocalResult;
using Triangle = PunctualVisibilityReference::Triangle;

namespace
{

constexpr std::array<std::int32_t, 3> kFilters{0, 1, 2}; // Of r.Shadows.Filter: hard, PCF and PCSS.

double GetRandom(std::mt19937& random, double low, double high)
{
    return low + (high - low) * (static_cast<double>(random()) / 4294967296.0);
}

struct LocalFixture : LocalShadowFixture
{
    explicit LocalFixture(rhi::Device& usedDevice)
        : LocalShadowFixture(usedDevice)
        , material(AddMaterial("Opaque", MaterialBuilder()))
        , quad(AddMesh("Quad", MeshSource::Quad()))
        , box(AddMesh("Box", MeshSource::Box()))
    {
    }

    // In the maps and in the reference.
    void AddBox(const glm::dvec3& center, const glm::dvec3& halfSize, double turn = 0.0)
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

    // Boxes of 10 cm around an inner space.
    void AddRoom(const glm::dvec3& center, const glm::dvec3& inner)
    {
        constexpr double kHalf = 0.05;
        for (int axis = 0; axis < 3; ++axis)
        {
            for (const double side : {-1.0, 1.0})
            {
                glm::dvec3 place = center;
                place[axis] += side * (inner[axis] + kHalf);
                glm::dvec3 size = inner + 2.0 * kHalf;
                size[axis] = kHalf;
                AddBox(place, size);
            }
        }
    }

    AssetId material;
    AssetId quad;
    AssetId box;
    std::vector<Triangle> triangles;
};

} // namespace

TEST_CASE("Local shadows: a room with a light has neither acne nor seams inside, and nothing gets out of it")
{
    RunValidated([](rhi::Device& device) {
        for (const double far : {0.0, 100000.0})
        {
            LocalFixture f(device);
            const glm::dvec3 center(far, 1.5, -far);
            const glm::dvec3 inner(3.0, 1.5, 4.0);
            f.AddRoom(center, inner);
            f.AddPoint(center + glm::dvec3(0.4, 0.3, -0.7), 12.0f, 0.03f);
            f.scene.camera->position = center + glm::dvec3(1.0, 0.0, 1.0);
            std::mt19937 random(17);
            std::vector<Point> inside;
            std::vector<Point> outside;
            for (int i = 0; i < 40000; ++i)
            {
                const int axis = i % 3;
                const double side = i % 2 == 0 ? 1.0 : -1.0;
                glm::dvec3 position(GetRandom(random, -1.0, 1.0), GetRandom(random, -1.0, 1.0),
                                    GetRandom(random, -1.0, 1.0));
                position[axis] = side;
                glm::vec3 normal(0.0f);
                normal[axis] = static_cast<float>(-side);
                // Not where the filter reaches the next wall: a real one hides a bit of it.
                inside.push_back({center + position * inner * glm::mix(glm::dvec3(0.985), glm::dvec3(1.0), glm::abs(glm::dvec3(normal))),
                                  normal});
                outside.push_back({center + position * (inner + 0.1), -normal});
            }
            for (const std::int32_t filter : kFilters)
            {
                if (far != 0.0 && filter != kFilters.back())
                {
                    continue;
                }
                const ScopedCVar filterCVar("r.Shadows.Filter", filter);
                std::uint32_t dark = 0;
                float darkest = 1.0f;
                for (const Result& result : f.EvaluateLocal(inside))
                {
                    dark += result.visibility < 1.0f ? 1u : 0u;
                    darkest = std::min(darkest, result.visibility);
                }
                std::uint32_t lit = 0;
                for (const Result& result : f.EvaluateLocal(outside))
                {
                    lit += result.visibility > 0.0f ? 1u : 0u;
                }
                // As above, but looking at the light, as if the wall had no thickness for its shading.
                std::vector<Point> facing = outside;
                for (Point& point : facing)
                {
                    point.normal = -point.normal;
                }
                std::uint32_t leaks = 0;
                for (const Result& result : f.EvaluateLocal(facing))
                {
                    leaks += result.visibility > 0.0f ? 1u : 0u;
                }
                MESSAGE("Filter ", filter, ", ", far, " m: ", dark, " dark points inside, the darkest with ", darkest, "; ", lit, " and ",
                        leaks, " lit ones outside, of ", inside.size());
                CHECK(dark == 0);
                CHECK(lit == 0);
                CHECK(leaks == 0);
            }
        }
    });
}

TEST_CASE("Local shadows: a straight edge has the exact penumbra, in the center of a face, in its edge and in its corner")
{
    RunValidated([](rhi::Device& device) {
        LocalFixture f(device);
        constexpr double kReceiver = 4.0;
        constexpr double kHalfSize = 0.6;
        const glm::dvec3 light(0.0, 0.0, 0.0);
        const std::size_t receiver = f.scene.meshes.size();
        f.AddStatic(f.quad, f.material, {});
        const std::size_t edge = f.scene.meshes.size();
        f.AddStatic(f.quad, f.material, {});
        f.AddPoint(light, 8.0f);
        f.scene.camera->position = {0.0, 0.0, 6.0};
        for (const glm::dvec3& toPoint : {glm::dvec3(0.02, 0.03, -1.0), glm::dvec3(1.0, 0.02, -1.0), glm::dvec3(1.0, 1.0, -1.0)})
        {
            const glm::dvec3 direction = glm::normalize(toPoint);
            const glm::dvec3 right = glm::normalize(glm::cross(direction, glm::dvec3(0.0, 1.0, 0.1)));
            const glm::dvec3 up = glm::cross(right, direction);
            for (const float source : {0.01f, 0.03f, 0.1f})
            {
                f.scene.punctualLights[0].sourceRadius = source;
                for (const double caster : {1.0, 2.0, 3.5})
                {
                    double largest = 0.0;
                    double mean = 0.0;
                    std::uint32_t count = 0;
                    double radiusInTexels = 0.0;
                    for (int turn = 0; turn < 4; ++turn)
                    {
                        const double angle = 0.2 + 0.785 * turn;
                        const glm::dvec3 out = right * std::cos(angle) + up * std::sin(angle);
                        const glm::dvec3 along = glm::cross(direction, out);
                        const glm::dquat rotation = glm::quat_cast(glm::dmat3(out, along, glm::cross(out, along)));
                        f.scene.meshes[receiver].world = {direction * kReceiver, rotation, {3.0, 3.0, 1.0}};
                        f.scene.meshes[edge].world = {direction * caster - out * kHalfSize, rotation,
                                                      {kHalfSize, kHalfSize, 1.0}};
                        // In the plane of the edge.
                        const double radius = PunctualVisibilityReference::GetPenumbraRadius(
                            static_cast<double>(source), caster, kReceiver);
                        std::vector<Point> points;
                        std::vector<double> offsets;
                        const double reach = std::max(1.5 * radius, 0.03);
                        for (int i = 0; i < 400; ++i)
                        {
                            const double offset = (i / 399.0 * 2.0 - 1.0) * reach;
                            offsets.push_back(offset);
                            points.push_back({direction * kReceiver + (out * offset + along * (0.0013 * (i % 7))) * (kReceiver / caster),
                                              glm::vec3(-direction)});
                        }
                        const std::vector<Result> results = f.EvaluateLocal(points);
                        // The size of a texel in the plane of the edge, across the axis of the face at the worst angle.
                        const double focal = (0.5 * results[0].side - 34.0);
                        const double z = caster * std::max({std::abs(direction.x), std::abs(direction.y), std::abs(direction.z)});
                        const double texel = z / focal;
                        const double narrowest = 1.5 * texel;
                        radiusInTexels = radius / texel;
                        const double real = std::max(radius, narrowest);
                        for (std::size_t i = 0; i < offsets.size(); ++i)
                        {
                            const double seen = static_cast<double>(results[i].visibility);
                            const double low = SunVisibilityReference::GetHalfPlane(offsets[i] - 0.75 * texel, real);
                            const double high = SunVisibilityReference::GetHalfPlane(offsets[i] + 0.75 * texel, real);
                            largest = std::max({largest, low - seen, seen - high});
                            mean += std::abs(seen - SunVisibilityReference::GetHalfPlane(offsets[i], real));
                            ++count;
                        }
                    }
                    MESSAGE("Towards ", direction.x, " ", direction.y, " ", direction.z, ", source of ", source, " m, edge at ", caster,
                            " m, radius of ", radiusInTexels, " texels: error of at most ", largest, ", mean ", mean / count);
                    CHECK(largest < 0.07);
                    CHECK(mean / count < 0.04);
                }
            }
        }
    });
}

TEST_CASE("Local shadows: a thin bar next to the bulb has a whole penumbra, without gaps nor steps")
{
    // The search of PCSS must not lose what is narrower than the distance between its samples.
    RunValidated([](rhi::Device& device) {
        LocalFixture f(device);
        constexpr double kReceiver = 2.5;
        constexpr double kSource = 0.035;
        f.AddStatic(f.quad, f.material, {0.0, 0.0, -kReceiver}, {6.0, 6.0, 1.0});
        const std::size_t bar = f.scene.meshes.size();
        f.AddStatic(f.quad, f.material, {});
        f.AddPoint(glm::dvec3(0.0), 8.0f, static_cast<float>(kSource));
        f.scene.camera->position = {0.0, 0.0, 4.0};
        for (const double distance : {0.2, 0.45, 0.9, 1.6})
        {
            for (const double halfWidth : {0.003, 0.0075, 0.015})
            {
                double steepest = 0.0;
                double largest = 0.0;
                double back = 0.0;
                for (const double place : {0.1, 0.52}) // Tangents: near the axis, and far from it.
                {
                    f.scene.meshes[bar].world = {{place * distance, 0.0, -distance}, glm::dquat(1.0, 0.0, 0.0, 0.0),
                                                 {halfWidth, 1.5 * distance, 1.0}};
                    const double radius = PunctualVisibilityReference::GetPenumbraRadius(kSource, distance, kReceiver);
                    const double reach = 1.3 * radius + halfWidth;
                    constexpr int kSteps = 500;
                    std::vector<Point> points;
                    for (int i = 0; i < kSteps; ++i)
                    {
                        const double x = place * distance + (i / (kSteps - 1.0) * 2.0 - 1.0) * reach;
                        points.push_back({{x * kReceiver / distance, 0.31, -kReceiver}, {0.0f, 0.0f, 1.0f}});
                    }
                    const std::vector<Result> results = f.EvaluateLocal(points);
                    CHECK(results[0].side == 1024);
                    // Out of the axis the source is a bit longer: the exact one is only for the first place.
                    for (int i = 0; i < kSteps; ++i)
                    {
                        const double seen = static_cast<double>(results[static_cast<std::size_t>(i)].visibility);
                        const double offset = (i / (kSteps - 1.0) * 2.0 - 1.0) * reach;
                        const double exact = 1.0 - SunVisibilityReference::GetHalfPlane(offset + halfWidth, radius)
                            + SunVisibilityReference::GetHalfPlane(offset - halfWidth, radius);
                        largest = place < 0.2 ? std::max(largest, std::abs(seen - exact)) : largest;
                        if (i > 0)
                        {
                            const double step =
                                seen - static_cast<double>(results[static_cast<std::size_t>(i - 1)].visibility);
                            steepest = std::max(steepest, std::abs(step));
                            back = std::max(back, offset < -halfWidth ? step : (offset > halfWidth ? -step : 0.0));
                        }
                    }
                }
                MESSAGE("A bar of ", 2000.0 * halfWidth, " mm at ", distance, " m: steps of at most ", steepest,
                        ", backwards of at most ", back, ", error of at most ", largest);
                CHECK(steepest < 0.05);
            }
        }
    });
}

TEST_CASE("Local shadows: a box, a post and a caster next to the bulb, against traced rays")
{
    RunValidated([](rhi::Device& device) {
        struct Case
        {
            std::string name;
            glm::dvec3 center;
            glm::dvec3 halfSize;
            double area;
            glm::dvec3 target;
        };
        const std::vector<Case> cases{
            {"A box on the ground", {1.0, 0.25, 0.4}, glm::dvec3(0.25), 0.8, {1.2, 0.0, 0.5}},
            {"A post", {-1.5, 0.75, 0.3}, {0.03, 0.75, 0.03}, 0.8, {-2.2, 0.0, 0.4}},
            {"A caster at 20 cm of the bulb", {0.05, 2.3, 0.03}, {0.05, 0.004, 0.05}, 1.2, {0.8, 0.0, 0.4}},
        };
        for (const Case& test : cases)
        {
            for (const float source : {0.01f, 0.05f})
            {
                LocalFixture f(device);
                f.AddGround(f.quad, f.material, 20.0);
                f.AddBox(test.center, test.halfSize, 0.4);
                const glm::dvec3 light(0.0, 2.5, 0.0);
                f.AddPoint(light, 10.0f, source);
                f.scene.camera->position = {0.0, 1.7, 3.0};
                std::mt19937 random(31);
                std::vector<Point> points;
                for (int i = 0; i < 2000; ++i)
                {
                    points.push_back({test.target
                                      + glm::dvec3(GetRandom(random, -test.area, test.area), 0.0,
                                                   GetRandom(random, -test.area, test.area))});
                }
                const std::vector<Result> results = f.EvaluateLocal(points);
                double sum = 0.0;
                double largest = 0.0;
                std::uint32_t partial = 0;
                for (std::size_t i = 0; i < points.size(); ++i)
                {
                    const double exact = PunctualVisibilityReference::Trace(
                        f.triangles, points[i].position + glm::dvec3(0.0, 1.0e-6, 0.0), light, static_cast<double>(source), 256);
                    const double error = std::abs(static_cast<double>(results[i].visibility) - exact);
                    partial += exact > 0.0 && exact < 1.0 ? 1u : 0u;
                    sum += error;
                    largest = std::max(largest, error);
                }
                MESSAGE(test.name, ", source of ", source, " m: mean error ", sum / static_cast<double>(points.size()), ", at most ",
                        largest, ", ", partial, " points in the penumbra, side ", results[0].side);
                CHECK(partial > 0);
                CHECK(sum / static_cast<double>(points.size()) < 0.03);
            }
        }
    });
}

TEST_CASE("Local shadows: the shadow of a box starts where it touches the ground")
{
    RunValidated([](rhi::Device& device) {
        LocalFixture f(device);
        f.AddGround(f.quad, f.material, 20.0);
        f.AddBox({0.0, 0.25, 0.0}, glm::dvec3(0.25));
        const glm::dvec3 light(-2.0, 2.0, 0.0);
        f.AddPoint(light, 8.0f, 0.03f);
        f.scene.camera->position = {0.0, 1.7, 4.0};
        std::vector<Point> points;
        for (int i = 0; i < 400; ++i)
        {
            points.push_back({{0.25 + 0.0005 * i, 0.0, 0.05}});
        }
        for (const std::int32_t filter : kFilters)
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", filter);
            const std::vector<Result> results = f.EvaluateLocal(points);
            const auto first =
                std::ranges::find_if(results, [](const Result& result) { return result.visibility < 0.5f; });
            const double gap = 0.0005 * static_cast<double>(first - results.begin());
            const double texel = 3.0 / (0.5 * results[0].side - 34.0);
            MESSAGE("Filter ", filter, ": a gap of ", gap * 1000.0, " mm, with texels of ", texel * 1000.0, " mm");
            CHECK(gap < 2.0 * texel);
        }
    });
}

TEST_CASE("Local shadows: a spot sees all of its cone, with one face or five")
{
    RunValidated([](rhi::Device& device) {
        for (const double degrees : {15.0, 60.0, 70.0, 90.0})
        {
            LocalFixture f(device);
            const glm::dvec3 direction = glm::normalize(glm::dvec3(0.2, -1.0, 0.1));
            const glm::dvec3 light(0.0, 3.0, 0.0);
            f.AddSpot(light, direction, 12.0f, degrees, 0.02f);
            f.AddGround(f.quad, f.material, 30.0);
            f.AddBox({0.9, 1.5, 0.2}, {0.2, 0.02, 0.2});
            f.scene.camera->position = {0.0, 2.0, 5.0};
            std::mt19937 random(3);
            std::vector<Point> points;
            for (int i = 0; i < 20000; ++i)
            {
                const glm::dvec3 position(GetRandom(random, -11.0, 11.0), 0.0, GetRandom(random, -11.0, 11.0));
                const glm::dvec3 toPoint = position - light;
                if (glm::length(toPoint) < 12.0
                    && glm::dot(glm::normalize(toPoint), direction) > std::cos(glm::radians(degrees)))
                {
                    points.push_back({position});
                }
            }
            REQUIRE(points.size() > 50);
            const std::vector<Result> results = f.EvaluateLocal(points);
            std::uint32_t wrong = 0;
            std::uint32_t shaded = 0;
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                const double exact = PunctualVisibilityReference::Trace(
                    f.triangles, points[i].position + glm::dvec3(0.0, 1.0e-6, 0.0), light, 0.1, 64); // A wide margin.
                shaded += exact == 0.0 ? 1u : 0u;
                wrong += exact == 1.0 && results[i].visibility != 1.0f ? 1u : 0u;
                wrong += exact == 0.0 && results[i].visibility != 0.0f ? 1u : 0u;
            }
            MESSAGE(degrees, " degrees: ", wrong, " wrong of ", points.size(), ", ", shaded, " in the shadow");
            CHECK(wrong == 0);
        }
    });
}

TEST_CASE("Local shadows: the largest maps are within what the device can allocate at once")
{
    RunValidated([](rhi::Device& device) {
        {
            LocalFixture f(device);
            f.AddGround(f.quad, f.material, 20.0);
            f.AddBox({0.0, 1.0, 0.0}, glm::dvec3(0.25));
            f.AddPoint({0.0, 2.0, 0.0}, 10.0f);
            f.SetSun({0.0, 1.0, 0.0});
            const ScopedCVar resolution("r.Shadows.CSM.Resolution", 8192);
            const ShadowFixture::Point under{{0.0, 0.0, 0.0}};
            CHECK(f.Evaluate(std::span(&under, 1))[0].visibility == 0.0f);
        }
        LocalFixture f(device);
        f.AddGround(f.quad, f.material, 20.0);
        f.AddBox({0.0, 1.0, 0.0}, glm::dvec3(0.25));
        f.AddPoint({0.0, 2.0, 0.0}, 10.0f);
        const ScopedCVar size("r.Shadows.Local.AtlasSize", 8192);
        const ScopedCVar pages("r.Shadows.Local.AtlasPages", 4);
        const Point below{{0.0, 0.0, 0.0}};
        CHECK(f.EvaluateLocal(std::span(&below, 1))[0].visibility == 0.0f);

        // As with a device that has a limit of 1 GiB, the least that Vulkan guarantees.
        nvrhi::TextureDesc desc;
        desc.dimension = nvrhi::TextureDimension::Texture2DArray;
        desc.width = desc.height = 8192;
        desc.arraySize = 4;
        desc.format = nvrhi::Format::D32;
        desc.isRenderTarget = true;
        desc.debugName = "Limited";
        desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
        CHECK(renderer::ShadowTextureFactory::GetByteSize(f.context, desc) >= 1ull << 30);
        const nvrhi::TextureHandle limited =
            renderer::ShadowTextureFactory::CreateSquare(f.context, desc, 1024, (1ull << 30) - 1);
        REQUIRE(limited);
        CHECK(limited->getDesc().width == 4096);
        const nvrhi::TextureHandle tiny = renderer::ShadowTextureFactory::CreateSquare(f.context, desc, 2048, 1024);
        REQUIRE(tiny);
        CHECK(tiny->getDesc().width == 2048);
    });
}
