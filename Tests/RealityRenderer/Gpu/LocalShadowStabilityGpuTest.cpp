// The shadows of point and spot lights at fixed points of the world while the camera, an object or a light moves: nothing may
// change but what has to. See docs/architecture/shadows.md.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "LocalShadowFixture.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

using namespace reality;
using core::AssetId;
using LocalPoint = LocalShadowFixture::LocalPoint;
using LocalResult = LocalShadowFixture::LocalResult;

namespace
{

constexpr float kTolerance = 1.0f / 255.0f;
constexpr std::array<std::int32_t, 3> kFilters{0, 1, 2}; // Of r.Shadows.Filter: hard, PCF and PCSS.

double GetRandom(std::mt19937& random, double low, double high)
{
    return low + (high - low) * (static_cast<double>(random()) / 4294967296.0);
}

// A point light, a spot with one face and another one with five, over a ground with posts, bars and a sphere with levels of
// detail. All of them static.
struct LocalStabilityFixture : LocalShadowFixture
{
    LocalStabilityFixture(rhi::Device& usedDevice, const glm::dvec3& sceneOrigin)
        : LocalShadowFixture(usedDevice)
        , origin(sceneOrigin)
        , material(AddMaterial("Opaque", MaterialBuilder()))
    {
        box = AddMesh("Box", MeshSource::Box());
        std::vector<MeshSource> lods;
        std::vector<float> errors;
        for (const std::uint32_t rows : {64u, 32u, 16u, 8u})
        {
            lods.push_back(MeshSource::Sphere(rows));
            errors.push_back(lods.size() == 1 ? 0.0f : 5.0f / static_cast<float>(rows * rows));
        }
        sphere = AddMesh("Sphere", MeshSource::Build(lods, errors));
        AddGround(AddMesh("Quad", MeshSource::Quad()), material, 200.0, origin);
        std::mt19937 random(2024);
        const std::array<glm::dvec3, 3> centers{glm::dvec3(0.0, 0.0, 0.0), glm::dvec3(9.0, 0.0, 2.0),
                                                glm::dvec3(-9.0, 0.0, -3.0)};
        for (std::uint32_t light = 0; light < centers.size(); ++light)
        {
            const glm::dvec3 center = origin + centers[light];
            const glm::dvec3 up(0.0, 1.0, 0.0);
            for (int i = 0; i < 12; ++i)
            {
                const double angle = 0.3 + 0.5236 * i;
                const glm::dvec3 out(std::cos(angle), 0.0, std::sin(angle));
                AddStatic(box, material, center + out * 1.1 + glm::dvec3(0.0, 0.6, 0.0), {0.015 + 0.002 * i, 0.6, 0.015},
                          glm::angleAxis(0.1 * i, up));
            }
            AddStatic(box, material, center + glm::dvec3(0.3, 1.4, -0.4), {0.5, 0.02, 0.05}, glm::angleAxis(0.7, up));
            AddStatic(sphere, material, center + glm::dvec3(-0.5, 0.3, 0.6), glm::dvec3(0.3));
            const glm::dvec3 place = center + glm::dvec3(0.05, 2.3, 0.02);
            if (light == 0)
            {
                AddPoint(place, 7.0f, 0.04f);
            }
            else
            {
                AddSpot(place, {0.1, -1.0, 0.05}, 7.0f, light == 1 ? 55.0 : 75.0, 0.04f);
            }
            for (int i = 0; i < 4000; ++i)
            {
                const double distance = 3.0 * std::sqrt(GetRandom(random, 0.0, 1.0));
                const double turn = GetRandom(random, 0.0, 6.2831853);
                points.push_back({center + glm::dvec3(std::cos(turn), 0.0, std::sin(turn)) * distance,
                                  {0.0f, 1.0f, 0.0f}, light});
            }
        }
        MoveTo({0.0, 2.0, 12.0});
    }

    // From the origin of the scene.
    void MoveTo(const glm::dvec3& position) { scene.camera->position = origin + position; }

    // Until every map is there and nothing is being replaced.
    std::vector<LocalResult> Settle(int frameCount = 24)
    {
        std::vector<LocalResult> results;
        for (int i = 0; i < frameCount; ++i)
        {
            results = EvaluateLocal(points);
        }
        return results;
    }

    glm::dvec3 origin;
    AssetId material;
    AssetId box;
    AssetId sphere;
    std::vector<LocalPoint> points;
};

float GetLargestChange(const std::vector<LocalResult>& a, const std::vector<LocalResult>& b)
{
    float largest = 0.0f;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        largest = std::max(largest, std::abs(a[i].visibility - b[i].visibility));
    }
    return largest;
}

std::uint32_t CountPartial(const std::vector<LocalResult>& results)
{
    return static_cast<std::uint32_t>(std::ranges::count_if(
        results, [](const LocalResult& result) { return result.visibility > 0.02f && result.visibility < 0.98f; }));
}

glm::dquat Turn(double degrees)
{
    return glm::angleAxis(glm::radians(degrees), glm::dvec3(0.0, 1.0, 0.0));
}

} // namespace

TEST_CASE("Local shadow stability: turning the camera changes nothing, not even a bit, and nothing is drawn")
{
    RunValidated([](rhi::Device& device) {
        LocalStabilityFixture f(device, glm::dvec3(0.0));
        for (const std::int32_t filter : kFilters)
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", filter);
            const std::vector<LocalResult> first = f.Settle(3);
            CHECK(CountPartial(first) + (filter == 0 ? 1000u : 0u) > 200);
            std::uint32_t changes = 0;
            std::uint32_t faces = 0;
            for (int i = 1; i <= 72; ++i)
            {
                f.scene.camera->rotation = Turn(5.0 * i);
                const std::vector<LocalResult> results = f.EvaluateLocal(f.points);
                faces += f.GetLocalStats().staticFaces + f.GetLocalStats().movableFaces;
                for (std::size_t point = 0; point < results.size(); ++point)
                {
                    changes += results[point].visibility != first[point].visibility ? 1u : 0u;
                }
            }
            CHECK(changes == 0);
            CHECK(faces == 0);
        }
    });
}

TEST_CASE("Local shadow stability: with everything still, no face is drawn in 300 frames")
{
    RunValidated([](rhi::Device& device) {
        LocalStabilityFixture f(device, glm::dvec3(0.0));
        f.scene.meshes[5].isMovable = true; // It could move, and does not.
        f.scene.punctualLights[1].isMovable = true;
        f.Settle();
        std::uint32_t staticFaces = 0;
        std::uint32_t movableFaces = 0;
        for (int i = 0; i < 300; ++i)
        {
            f.EvaluateLocal(std::span(f.points).first(1));
            staticFaces += f.GetLocalStats().staticFaces;
            movableFaces += f.GetLocalStats().movableFaces;
            CHECK(f.GetLocalStats().lights == 3);
        }
        CHECK(staticFaces == 0);
        CHECK(movableFaces == 0);
    });
}

TEST_CASE("Local shadow stability: the edges stay still while the camera moves, also far from the origin")
{
    RunValidated([](rhi::Device& device) {
        for (const double far : {0.0, 100000.0})
        {
            LocalStabilityFixture f(device, {far, 0.0, -far});
            for (const std::int32_t filter : kFilters)
            {
                if (far != 0.0 && filter != kFilters.back())
                {
                    continue; // What the distance could break is common to all of them.
                }
                const ScopedCVar filterCVar("r.Shadows.Filter", filter);
                f.MoveTo({0.0, 2.0, 12.0});
                const std::vector<LocalResult> first = f.Settle(20);
                float largest = 0.0f;
                std::uint32_t over = 0;
                for (int i = 0; i < 200; ++i)
                {
                    f.MoveTo({0.0031 * i, 2.0 + 0.0007 * i, 12.0 - 0.0043 * i});
                    const std::vector<LocalResult> results = f.EvaluateLocal(f.points);
                    CHECK(results[0].previousBlend == 0.0f);
                    for (std::size_t point = 0; point < results.size(); ++point)
                    {
                        const float change = std::abs(results[point].visibility - first[point].visibility);
                        largest = std::max(largest, change);
                        over += change > kTolerance ? 1u : 0u;
                    }
                }
                MESSAGE("Filter ", filter, ", ", far, " m from the origin: changes of at most ", largest, ", ", over, " over 1/255");
                if (filter == 0)
                {
                    // A hard edge has nothing between 0 and 1: a point that is exactly in it may change of side with the
                    // rounding of the position relative to the camera.
                    CHECK(over <= 200 * 2);
                }
                else
                {
                    CHECK(largest <= kTolerance);
                }
            }
        }
    });
}

TEST_CASE("Local shadow stability: a change of resolution is not a jump, and without the blend it is")
{
    RunValidated([](rhi::Device& device) {
        for (const std::int32_t blendFrames : {16, 0})
        {
            const ScopedCVar blend("r.Shadows.Local.BlendFrames", blendFrames);
            LocalStabilityFixture f(device, glm::dvec3(0.0));
            f.MoveTo({0.0, 2.0, 80.0});
            std::vector<LocalResult> previous = f.Settle();
            float largest = 0.0f;
            std::uint32_t sides = 0;
            for (double distance = 80.0; distance > 5.0; distance *= 0.985)
            {
                f.MoveTo({0.0, 2.0, distance});
                const std::vector<LocalResult> results = f.EvaluateLocal(f.points);
                largest = std::max(largest, GetLargestChange(results, previous));
                sides += results[0].side != previous[0].side ? 1u : 0u;
                previous = results;
            }
            MESSAGE("Mixed in ", blendFrames, " frames: ", sides, " changes of side, and at most ", largest, " in a frame");
            CHECK(sides >= 2);
            if (blendFrames != 0)
            {
                CHECK(largest <= 1.0f / 17.0f + kTolerance);
            }
            else
            {
                CHECK(largest > 0.2f); // The negative control.
            }
        }
    });
}

TEST_CASE("Local shadow stability: a shadow goes over the edge of the cube without a step, and without the blend it does not")
{
    RunValidated([](rhi::Device& device) {
        LocalShadowFixture f(device);
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        const AssetId box = f.AddMesh("Box", MeshSource::Box());
        f.AddGround(f.AddMesh("Quad", MeshSource::Quad()), material, 20.0);
        // A long bar, almost along the lines of the ground where x = z, which is the edge of two faces.
        const glm::dvec3 light(0.0, 1.0, 0.0);
        for (int i = 0; i < 9; ++i)
        {
            f.AddStatic(box, material, {0.4 + 0.12 * i, 0.5, 0.75 + 0.0117 * i}, {0.012, 0.012, 0.9},
                        glm::angleAxis(0.3, glm::dvec3(0.0, 1.0, 0.0)));
        }
        f.AddPoint(light, 6.0f, 0.02f);
        f.scene.camera->position = {0.0, 2.0, 5.0};
        // Lines of points that cross the diagonal, and others in the middle of a face, in steps of 1/8 of a texel.
        const auto measure = [&](bool isInEdge) {
            f.EvaluateLocal(std::vector<LocalPoint>{{{1.0, 0.0, 0.0}}});
            std::vector<LocalPoint> points;
            constexpr int kLines = 60;
            constexpr int kSteps = 240;
            for (int line = 0; line < kLines; ++line)
            {
                // From the light, x = z is the edge between the faces that look at +X and at +Z; the ground is in both, because it
                // is less than 1 m under the light for more than 1 m away.
                const double away = 1.15 + 0.012 * line;
                const double texel = away / (0.5 * 1024 - 34.0);
                const glm::dvec3 base = isInEdge ? glm::dvec3(away, 0.0, away) : glm::dvec3(away, 0.0, 0.35 * away);
                for (int step = 0; step < kSteps; ++step)
                {
                    points.push_back({base + glm::dvec3(0.0, 0.0, texel / 8.0 * (step - kSteps / 2))});
                }
            }
            const std::vector<LocalResult> results = f.EvaluateLocal(points);
            CHECK(results[0].side == 1024);
            float largest = 0.0f;
            std::uint32_t partial = 0;
            for (std::size_t i = 1; i < results.size(); ++i)
            {
                partial += results[i].visibility > 0.05f && results[i].visibility < 0.95f ? 1u : 0u;
                if (i % kSteps != 0)
                {
                    largest = std::max(largest, std::abs(results[i].visibility - results[i - 1].visibility));
                }
            }
            CHECK(partial > 100);
            return largest;
        };
        const float middle = measure(false);
        const float edge = measure(true);
        const ScopedCVar noBlend("r.Shadows.Local.FaceBlend", 0.0f);
        const float withoutBlend = measure(true);
        MESSAGE("Steps of at most ", middle, " in the middle of a face, ", edge, " in its edge and ", withoutBlend,
                " there without the blend");
        CHECK(edge <= 1.3f * middle + kTolerance);
        CHECK(withoutBlend > 1.5f * edge);
    });
}

TEST_CASE("Local shadow stability: an object that moves changes nothing but its shadow")
{
    RunValidated([](rhi::Device& device) {
        LocalStabilityFixture f(device, glm::dvec3(0.0));
        const std::vector<LocalResult> without = f.Settle(3);
        const std::size_t ball = f.scene.meshes.size();
        f.AddInstance(f.sphere, f.material, {0.0, 1.0, 0.0}).world.m_scale = glm::dvec3(0.2);
        std::uint32_t wrong = 0;
        std::uint32_t shaded = 0;
        for (int i = 0; i < 80; ++i)
        {
            const glm::dvec3 center(-3.0 + 0.15 * i, 1.0, 0.2);
            f.scene.meshes[ball].world.m_position = center;
            const std::vector<LocalResult> results = f.EvaluateLocal(f.points);
            CHECK((i == 0 || f.GetLocalStats().staticFaces == 0));
            CHECK(f.GetLocalStats().movableFaces > 0);
            CHECK(f.GetLocalStats().movableFaces < 12);
            for (std::size_t point = 0; point < results.size(); ++point)
            {
                const glm::dvec3 light = f.scene.punctualLights[f.points[point].light].position;
                const glm::dvec3 ray = light - f.points[point].position;
                const double t =
                    std::clamp(glm::dot(center - f.points[point].position, ray) / glm::dot(ray, ray), 0.0, 1.0);
                const double distance = glm::length(f.points[point].position + ray * t - center) - 0.2;
                // Where there was a penumbra already, the search finds the ball too, with little weight.
                const float tolerance = without[point].visibility == 1.0f ? 0.0f : 0.01f;
                wrong += distance > 0.1 && std::abs(results[point].visibility - without[point].visibility) > tolerance ? 1u : 0u;
                // The coarsest level of detail of the sphere is inside of it.
                wrong += distance < -0.05 && results[point].visibility > 0.01f ? 1u : 0u;
                shaded += distance < -0.05 ? 1u : 0u;
            }
        }
        CHECK(wrong == 0);
        CHECK(shaded > 500);
        f.scene.meshes.pop_back();
        f.scene.materials.pop_back();
        CHECK(GetLargestChange(f.EvaluateLocal(f.points), without) == 0.0f);
        CHECK(f.GetLocalStats().movableFaces == 0);
    });
}

TEST_CASE("Local shadow stability: with the cache and without it, the same shadow")
{
    RunValidated([](rhi::Device& device) {
        LocalStabilityFixture f(device, glm::dvec3(0.0));
        for (std::size_t i = 1; i < f.scene.meshes.size(); i += 3)
        {
            f.scene.meshes[i].isMovable = true;
        }
        std::uint32_t changes = 0;
        for (int i = 0; i < 16; ++i)
        {
            f.scene.meshes[4].world.m_position.x += 0.03; // It can move.
            f.scene.meshes[6].world.m_position.x += 0.02; // It is static, and moves too.
            f.scene.punctualLights[2].position.y += i < 6 ? 0.02 : 0.0; // Until it is kept again.
            const std::vector<LocalResult> with = f.EvaluateLocal(f.points);
            std::vector<LocalResult> without;
            {
                const ScopedCVar cache("r.Shadows.Cache.Enabled", false);
                without = f.EvaluateLocal(f.points);
            }
            for (std::size_t point = 0; point < with.size(); ++point)
            {
                changes += std::abs(with[point].visibility - without[point].visibility) > kTolerance ? 1u : 0u;
            }
        }
        CHECK(changes == 0);
    });
}

TEST_CASE("Local shadow stability: a light that enters the view while turning neither leaks nor appears at once")
{
    // Rooms around the camera, closed, with a light in each one, and with room in the atlas only for some of them. Outside of the
    // walls there must be no light in any frame. Inside, it may only grow little by little.
    RunValidated([](rhi::Device& device) {
        const ScopedCVar atlas("r.Shadows.Local.AtlasSize", 2048);
        const ScopedCVar farLayer("r.Shadows.PCSS.FarLayer", false);
        for (const std::int32_t facesPerFrame : {36, 6})
        {
            const ScopedCVar faces("r.Shadows.Local.FacesPerFrame", facesPerFrame);
            LocalShadowFixture f(device);
            const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
            const AssetId box = f.AddMesh("Box", MeshSource::Box());
            constexpr std::uint32_t kRooms = 16;
            std::vector<LocalPoint> outside;
            std::vector<LocalPoint> inside;
            for (std::uint32_t room = 0; room < kRooms; ++room)
            {
                const double angle = 6.2831853 / kRooms * room;
                const glm::dvec3 center(14.0 * std::sin(angle), 1.0, -14.0 * std::cos(angle));
                for (int axis = 0; axis < 3; ++axis)
                {
                    for (const double side : {-1.0, 1.0})
                    {
                        glm::dvec3 place = center;
                        place[axis] += side * 1.05;
                        glm::dvec3 size(1.1);
                        size[axis] = 0.05;
                        f.AddStatic(box, material, place, size);
                        glm::vec3 normal(0.0f);
                        normal[axis] = static_cast<float>(-side);
                        for (int i = 0; i < 8; ++i)
                        {
                            glm::dvec3 offset(0.1 * i - 0.35, 0.05 * i - 0.2, 0.3 - 0.07 * i);
                            offset[axis] = side * 1.15;
                            outside.push_back({center + offset, normal, room});
                            offset[axis] = side;
                            inside.push_back({center + offset, normal, room});
                        }
                    }
                }
                f.AddPoint(center, 5.0f, 0.02f);
            }
            std::vector<LocalPoint> all = outside;
            all.insert(all.end(), inside.begin(), inside.end());
            f.scene.camera->position = {0.0, 1.0, 0.0};
            std::vector<std::uint32_t> sides(kRooms, 0);
            std::vector<float> light(kRooms, 0.0f);
            std::uint32_t leaks = 0;
            std::uint32_t jumps = 0;
            std::uint32_t resized = 0;
            std::uint32_t waiting = 0;
            for (int frame = 0; frame < 360; ++frame)
            {
                const double yaw = 4.0 * frame;
                f.scene.camera->rotation = Turn(-yaw);
                const std::vector<LocalResult> results = f.EvaluateLocal(all);
                waiting += f.GetLocalStats().waitingLights;
                for (std::size_t i = 0; i < outside.size(); ++i)
                {
                    leaks += results[i].visibility > 0.0f ? 1u : 0u;
                }
                for (std::uint32_t room = 0; room < kRooms; ++room)
                {
                    // Well inside of the view of 90 degrees, in this frame and in the last one.
                    const double from = std::remainder(360.0 / kRooms * room - yaw, 360.0);
                    const bool isSeen = std::abs(from) < 35.0;
                    const LocalResult& result = results[outside.size() + std::size_t{room} * 48];
                    if (isSeen && frame > 30)
                    {
                        resized += sides[room] != 0 && sides[room] != result.side ? 1u : 0u;
                        jumps += result.visibility - light[room] > 1.0f / 16.0f + kTolerance ? 1u : 0u;
                        jumps += result.visibility < light[room] ? 1u : 0u;
                    }
                    sides[room] = result.side;
                    light[room] = result.visibility;
                }
            }
            MESSAGE(facesPerFrame, " faces for each frame: ", leaks, " leaks, ", jumps, " jumps, ", resized,
                    " changes of side in sight, ", waiting, " lights that waited");
            CHECK(leaks == 0);
            CHECK(jumps == 0);
            CHECK(resized == 0);
        }
    });
}
