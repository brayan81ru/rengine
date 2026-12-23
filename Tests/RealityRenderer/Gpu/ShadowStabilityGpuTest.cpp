// The shadow of the Sun at fixed points of the world while the camera, an object or the light moves: nothing may change
// but what has to. See docs/architecture/shadows.md.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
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
#include <functional>
#include <numbers>
#include <random>
#include <span>
#include <vector>

using namespace reality;
using core::AssetId;
using core::MaterialBlendMode;
using renderer::CascadeSettings;
using Point = ShadowFixture::Point;
using Result = ShadowFixture::Result;

namespace
{

constexpr std::size_t kCascades = CascadeSettings::kMaxCount;
constexpr int kPointsPerCascade = 4000;

// A group of objects and points for each cascade, away from its transitions, and as large as its texels.
constexpr std::array<double, kCascades> kGroupDistances{3.6, 14.0, 40.0, 119.0};
constexpr std::array<double, kCascades> kGroupScales{1.0, 2.0, 5.4, 16.0};
constexpr double kPointRadius = 2.5; // Of a group with a scale of 1.

double GetRandom(std::mt19937& random, double low, double high)
{
    return low + (high - low) * (static_cast<double>(random()) / 4294967296.0);
}

renderer::CascadeLayout::Shapes GetShapes()
{
    return renderer::CascadeLayout::MakeShapes(CascadeSettings::FromCVars(CascadeSettings::kMaxResolution),
                                               renderer::ShadowFilterSettings::FromCVars().maxRadius);
}

// Edges in several angles, thin posts, a fence with holes and meshes with levels of detail.
struct StabilityFixture : ShadowFixture
{
    StabilityFixture(rhi::Device& usedDevice, const glm::dvec3& sceneOrigin)
        : ShadowFixture(usedDevice)
        , origin(sceneOrigin)
    {
        const AssetId opaque = AddMaterial("Opaque", MaterialBuilder());
        std::vector<std::array<std::uint8_t, 4>> texels(16 * 16);
        for (std::size_t i = 0; i < texels.size(); ++i)
        {
            texels[i] = {255, 255, 255, static_cast<std::uint8_t>(i % 4 == 0 || i / 16 % 4 == 0 ? 255 : 0)};
        }
        const AssetId fence = AddMaterial("Fence", MaterialBuilder()
                                                       .Blend(MaterialBlendMode::Masked)
                                                       .Texture("BaseColorTexture", AddTexture("Fence", 16, 16, texels)));
        const AssetId quad = AddMesh("Quad", MeshSource::Quad());
        const AssetId box = AddMesh("Box", MeshSource::Box());
        std::vector<MeshSource> lods;
        std::vector<float> errors;
        for (const std::uint32_t rows : {64u, 32u, 16u, 8u})
        {
            lods.push_back(MeshSource::Sphere(rows));
            errors.push_back(lods.size() == 1 ? 0.0f : 5.0f / static_cast<float>(rows * rows));
        }
        const AssetId sphere = AddMesh("Sphere", MeshSource::Build(lods, errors));

        AddGround(quad, opaque, 400.0, origin);
        std::mt19937 random(2024);
        const glm::dvec3 up(0.0, 1.0, 0.0);
        for (std::size_t i = 0; i < kCascades; ++i)
        {
            const double scale = kGroupScales[i];
            const double angle = 0.4 + 1.7 * static_cast<double>(i);
            const glm::dvec3 center = origin + glm::dvec3(std::cos(angle), 0.0, std::sin(angle)) * kGroupDistances[i];
            const auto add = [&](AssetId mesh, AssetId material, const glm::dvec3& position, const glm::dvec3& size,
                                 double turn) {
                AddStatic(mesh, material, center + position * scale, size * scale, glm::angleAxis(turn, up));
            };
            add(box, opaque, {-0.8, 0.4, -0.6}, {0.3, 0.4, 0.3}, 0.3);
            add(box, opaque, {0.9, 0.2, 0.7}, {0.5, 0.2, 0.1}, 1.234);
            add(box, opaque, {0.1, 1.1, -1.2}, {0.6, 0.02, 0.3}, 0.777); // It does not touch the ground.
            for (int post = 0; post < 6; ++post)
            {
                add(box, opaque, {-1.5 + 0.5 * post, 0.6, 1.4}, {0.012 + 0.004 * post, 0.6, 0.012}, 0.1 * post);
            }
            add(quad, fence, {0.2, 0.5, 0.1}, {0.6, 0.5, 1.0}, 0.5);
            add(sphere, opaque, {-0.3, 0.3, 0.6}, {0.3, 0.3, 0.3}, 0.0);
            for (int point = 0; point < kPointsPerCascade; ++point)
            {
                const double distance = kPointRadius * scale * std::sqrt(GetRandom(random, 0.0, 1.0));
                const double turn = GetRandom(random, 0.0, 2.0 * std::numbers::pi);
                points.push_back({center + glm::dvec3(std::cos(turn), 0.0, std::sin(turn)) * distance});
            }
        }
        SetSun({0.5, 0.8, 0.33});
        MoveTo(glm::dvec3(0.0));
    }

    // From the origin of the scene.
    void MoveTo(const glm::dvec3& position) { scene.camera->position = origin + position; }

    // Everything but the camera.
    void MoveScene(const glm::dvec3& offset)
    {
        for (renderer::MeshProxy& mesh : scene.meshes)
        {
            mesh.world.m_position += offset;
        }
        for (Point& point : points)
        {
            point.position += offset;
        }
    }

    std::span<const Point> GetPoints(std::size_t cascade) const
    {
        return std::span(points).subspan(cascade * kPointsPerCascade, kPointsPerCascade);
    }

    glm::dvec3 origin;
    std::vector<Point> points;
};

// How much each point changes.
class Range
{
public:
    void Add(const std::vector<Result>& results)
    {
        if (m_low.empty())
        {
            m_low = m_high = m_previous = results;
        }
        for (std::size_t i = 0; i < results.size(); ++i)
        {
            m_low[i].visibility = std::min(m_low[i].visibility, results[i].visibility);
            m_high[i].visibility = std::max(m_high[i].visibility, results[i].visibility);
            m_step = std::max(m_step, std::abs(results[i].visibility - m_previous[i].visibility));
        }
        m_previous = results;
    }

    // In all the sequence, of the point that changes the most.
    float GetLargest() const
    {
        float largest = 0.0f;
        for (std::size_t i = 0; i < m_low.size(); ++i)
        {
            largest = std::max(largest, m_high[i].visibility - m_low[i].visibility);
        }
        return largest;
    }

    std::uint32_t CountOver(float limit) const
    {
        std::uint32_t count = 0;
        for (std::size_t i = 0; i < m_low.size(); ++i)
        {
            count += m_high[i].visibility - m_low[i].visibility > limit ? 1u : 0u;
        }
        return count;
    }

    float GetLargestStep() const { return m_step; } // From one frame to the next one.

    // Those in an edge, where there is something to see.
    std::uint32_t CountPartial() const
    {
        std::uint32_t count = 0;
        for (const Result& result : m_low)
        {
            count += result.visibility > 0.02f && result.visibility < 0.98f ? 1u : 0u;
        }
        return count;
    }

private:
    std::vector<Result> m_low;
    std::vector<Result> m_high;
    std::vector<Result> m_previous;
    float m_step = 0.0f;
};

constexpr float kTolerance = 1.0f / 255.0f;
constexpr int kFrames = 200;

} // namespace

TEST_CASE("Shadow stability: turning the camera changes nothing, not even a bit")
{
    RunValidated([](rhi::Device& device) {
        StabilityFixture f(device, {0.0, 0.0, 0.0});
        for (const bool isCaching : {true, false})
        {
            const ScopedCVar cache("r.Shadows.Cache.Enabled", isCaching);
            f.scene.camera->rotation = glm::dquat(1.0, 0.0, 0.0, 0.0);
            const std::vector<Result> first = f.Evaluate(f.points);
            std::uint32_t changes = 0;
            for (int i = 1; i <= 515; ++i)
            {
                f.scene.camera->rotation = glm::angleAxis(glm::radians(0.7 * i), glm::dvec3(0.0, 1.0, 0.0))
                    * glm::angleAxis(0.5 * std::sin(0.1 * i), glm::dvec3(1.0, 0.0, 0.0));
                const std::vector<Result> results = f.Evaluate(f.points);
                for (std::size_t point = 0; point < results.size(); ++point)
                {
                    changes += results[point].visibility != first[point].visibility
                            || results[point].casterDistance != first[point].casterDistance
                            || results[point].cascade != first[point].cascade
                        ? 1u
                        : 0u;
                }
                if (isCaching)
                {
                    CHECK(f.GetStats().staticCascades == 0);
                }
            }
            CHECK(changes == 0);
        }
    });
}

TEST_CASE("Shadow stability: edges stay still while the camera moves a seventh of a texel in each frame")
{
    RunValidated([](rhi::Device& device) {
        const renderer::CascadeLayout::Shapes shapes = GetShapes();
        const glm::dvec3 direction = glm::normalize(glm::dvec3(0.83, 0.11, -0.47));
        for (const double far : {0.0, 100000.0})
        {
            StabilityFixture f(device, {far, 0.0, -far});
            for (std::size_t cascade = 0; cascade < kCascades; ++cascade)
            {
                // With the smallest guard the map moves several times in the sequence.
                for (const bool isCaching : {true, false})
                {
                    const ScopedCVar cache("r.Shadows.Cache.Enabled", isCaching);
                    const ScopedCVar guard("r.Shadows.Cache.Guard", 0.02f);
                    Range range;
                    std::uint32_t updates = 0;
                    for (int i = 0; i < kFrames; ++i)
                    {
                        f.MoveTo(direction * (shapes[cascade].texelSize / 7.0 * i));
                        const std::vector<Result> results = f.Evaluate(f.GetPoints(cascade));
                        updates += f.GetStats().staticCascades;
                        CHECK(std::ranges::all_of(results, [&](const Result& result) {
                            return result.cascade == cascade && result.blend == 0.0f;
                        }));
                        range.Add(results);
                    }
                    MESSAGE(far, " m from the origin, cascade ", cascade, ", cache ", isCaching, ": ", updates,
                            " maps, changes of at most ", range.GetLargest(), " (", range.CountOver(kTolerance),
                            " points over 1/255), ", range.CountPartial(), " points in an edge");
                    CHECK(range.CountPartial() > 50);
                    CHECK(range.GetLargest() <= kTolerance);
                    CHECK(updates >= (isCaching ? 4u : 4u * kFrames));
                }
            }
        }
    });
}

TEST_CASE("Shadow stability: without the texels fixed to the world, the same test fails")
{
    // The negative control. The scene moves and the camera does not, so the texels go with the camera as if the maps were
    // centered on it: what each point sees of the world is the same as in the previous test.
    RunValidated([](rhi::Device& device) {
        const renderer::CascadeLayout::Shapes shapes = GetShapes();
        const glm::dvec3 direction = glm::normalize(glm::dvec3(0.83, 0.11, -0.47));
        StabilityFixture f(device, {0.0, 0.0, 0.0});
        for (std::size_t cascade = 0; cascade < kCascades; ++cascade)
        {
            Range range;
            for (int i = 0; i < kFrames / 4; ++i)
            {
                range.Add(f.Evaluate(f.GetPoints(cascade)));
                f.MoveScene(direction * (-shapes[cascade].texelSize / 7.0));
            }
            f.MoveScene(direction * (shapes[cascade].texelSize / 7.0 * (kFrames / 4)));
            MESSAGE("Cascade ", cascade, ": changes of at most ", range.GetLargest(), ", ", range.CountOver(kTolerance),
                    " points over 1/255");
            CHECK(range.GetLargest() > 0.25f);
            CHECK(range.CountOver(kTolerance) > 100);
        }
    });
}

TEST_CASE("Shadow stability: a point goes through all the cascades without a jump")
{
    RunValidated([](rhi::Device& device) {
        StabilityFixture f(device, {0.0, 0.0, 0.0});
        const std::span<const Point> points = f.GetPoints(1);
        const glm::dvec3 center = points[0].position;
        const CascadeSettings settings = CascadeSettings::FromCVars(CascadeSettings::kMaxResolution);
        std::vector<Result> previous;
        float largest = 0.0f;
        std::uint32_t jumps = 0;
        std::array<std::uint32_t, kCascades + 1> used{};
        constexpr double kStep = 0.005; // Of the distance.
        for (double distance = 2.0; distance < 230.0; distance *= 1.0 + kStep)
        {
            f.scene.camera->position = center + glm::normalize(glm::dvec3(0.6, 0.3, 0.7)) * distance;
            const std::vector<Result> results = f.Evaluate(points);
            for (std::size_t i = 0; i < results.size(); ++i)
            {
                ++used[results[i].cascade];
                if (previous.empty())
                {
                    continue;
                }
                const float change = std::abs(results[i].visibility - previous[i].visibility);
                largest = std::max(largest, change);
                // 1.5 is the largest slope of smoothstep. The distance of a point changes, at most, what the camera moves.
                const double radius = GetShapes()[std::min<std::size_t>(previous[i].cascade, kCascades - 1)].radius;
                const double allowed = 1.5 * kStep * distance / (settings.transition * radius) + 0.02;
                jumps += change > allowed ? 1u : 0u;
            }
            previous = results;
        }
        MESSAGE("Changes of at most ", largest, " in a frame");
        CHECK(jumps == 0);
        for (const std::uint32_t count : used)
        {
            CHECK(count > 0);
        }
        // Out of the last one there is light.
        CHECK(std::ranges::all_of(previous, [](const Result& result) { return result.visibility == 1.0f; }));
    });
}

TEST_CASE("Shadow stability: an object that moves changes nothing but its shadow")
{
    RunValidated([](rhi::Device& device) {
        StabilityFixture f(device, {0.0, 0.0, 0.0});
        const std::vector<Result> without = f.Evaluate(f.points);
        const AssetId material = f.AddMaterial("Moving", MaterialBuilder());
        renderer::MeshProxy& ball = f.AddInstance(f.AddMesh("Ball", MeshSource::Sphere(48)), material, glm::dvec3(0.0));
        ball.world.m_scale = glm::dvec3(0.5);
        const glm::dvec3 toLight = -glm::normalize(glm::dvec3(f.scene.directionalLights[0].direction));
        const renderer::CascadeLayout::Shapes shapes = GetShapes();
        std::uint32_t wrong = 0;
        std::uint32_t shaded = 0;
        std::uint32_t movable = 0;
        for (int i = 0; i < 150; ++i)
        {
            // Over the first two groups.
            f.scene.meshes.back().world.m_position = glm::mix(f.GetPoints(0)[0].position, f.GetPoints(1)[0].position,
                                                              i / 150.0)
                + glm::dvec3(0.0, 1.5, 0.0);
            const glm::dvec3 center = f.scene.meshes.back().world.m_position;
            const std::vector<Result> results = f.Evaluate(f.points);
            CHECK((i == 0 || f.GetStats().staticCascades == 0));
            movable += f.GetStats().movableCascades;
            for (std::size_t point = 0; point < results.size(); ++point)
            {
                const glm::dvec3 toCenter = center - f.points[point].position;
                const double distance = glm::length(toCenter - toLight * glm::dot(toCenter, toLight)) - 0.5;
                const double margin =
                    3.0 * shapes[std::min<std::size_t>(results[point].cascade + 1u, kCascades - 1)].texelSize;
                wrong += distance > margin && results[point].visibility != without[point].visibility ? 1u : 0u;
                shaded += distance < -margin && results[point].visibility == 0.0f ? 1u : 0u;
                wrong += distance < -margin && results[point].visibility != 0.0f ? 1u : 0u;
            }
        }
        CHECK(wrong == 0);
        CHECK(shaded > 1000);
        // Only the maps where the ball is: the first one does not reach the second group, but the others have all.
        CHECK(movable < 150 * kCascades);
        CHECK(movable >= 150 * (kCascades - 1));

        // Without it, the static maps are read again.
        f.scene.meshes.pop_back();
        f.scene.materials.pop_back();
        const std::vector<Result> again = f.Evaluate(f.points);
        CHECK(f.GetStats().movableCascades == 0);
        std::uint32_t changes = 0;
        for (std::size_t point = 0; point < again.size(); ++point)
        {
            changes += again[point].visibility != without[point].visibility ? 1u : 0u;
        }
        CHECK(changes == 0);
    });
}

TEST_CASE("Shadow stability: with the cache and without it, the same shadow")
{
    RunValidated([](rhi::Device& device) {
        StabilityFixture f(device, {0.0, 0.0, 0.0});
        for (std::size_t i = 0; i < f.scene.meshes.size(); i += 3)
        {
            f.scene.meshes[i].isMovable = true;
        }
        const auto evaluate = [&](bool isCaching) {
            const ScopedCVar cache("r.Shadows.Cache.Enabled", isCaching);
            return f.Evaluate(f.points);
        };
        std::uint32_t changes = 0;
        for (int i = 0; i < 10; ++i)
        {
            f.MoveTo({0.3 * i, 0.0, 0.1 * i});
            // Something static moves too: it must not stay in the cache.
            f.scene.meshes[10].world.m_position.x += 0.05;
            const std::vector<Result> with = evaluate(true);
            const std::vector<Result> without = evaluate(false);
            for (std::size_t point = 0; point < with.size(); ++point)
            {
                changes += std::abs(with[point].visibility - without[point].visibility) > kTolerance ? 1u : 0u;
            }
        }
        CHECK(changes == 0);
    });
}
