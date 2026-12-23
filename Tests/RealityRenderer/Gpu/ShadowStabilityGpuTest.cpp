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
#include <cstdint>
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
                                               renderer::ShadowFilterSettings::FromCVars().GetReach());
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
constexpr std::array<std::int32_t, 3> kFilters{0, 1, 2}; // Of r.Shadows.Filter: hard, PCF and PCSS.

} // namespace

TEST_CASE("Shadow stability: turning the camera changes nothing, not even a bit")
{
    RunValidated([](rhi::Device& device) {
        StabilityFixture f(device, {0.0, 0.0, 0.0});
        for (const std::int32_t filter : kFilters)
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", filter);
            for (const bool isCaching : {true, false})
            {
                const ScopedCVar cache("r.Shadows.Cache.Enabled", isCaching);
                f.scene.camera->rotation = glm::dquat(1.0, 0.0, 0.0, 0.0);
                const std::vector<Result> first = f.Evaluate(f.points);
                std::uint32_t changes = 0;
                for (int i = 1; i <= 129; ++i)
                {
                    f.scene.camera->rotation = glm::angleAxis(glm::radians(2.8 * i), glm::dvec3(0.0, 1.0, 0.0))
                        * glm::angleAxis(0.5 * std::sin(0.4 * i), glm::dvec3(1.0, 0.0, 0.0));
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
            for (const std::int32_t filter : kFilters)
            {
                if (far != 0.0 && filter != kFilters.back())
                {
                    continue; // What the distance could break is common to all of them.
                }
                const ScopedCVar filterCVar("r.Shadows.Filter", filter);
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
                        MESSAGE("Filter ", filter, ", ", far, " m from the origin, cascade ", cascade, ", cache ", isCaching, ": ", updates,
                                " maps, changes of at most ", range.GetLargest(), " (", range.CountOver(kTolerance),
                                " points over 1/255), ", range.CountPartial(), " points in an edge");
                        CHECK(range.CountPartial() > 50);
                        // When a map moves, the rasterizer rounds the vertices again, to 1/256 of a texel. Where the edge
                        // of a triangle goes through the center of a texel that may change it, once for each move and with
                        // the weight of one texel in the filter. The rest, never.
                        CHECK(range.CountOver(kTolerance) <= 1);
                        CHECK(range.GetLargest() < 4.0f / 255.0f);
                        CHECK(updates >= (isCaching ? 4u : 4u * kFrames));
                    }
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
        for (const std::int32_t filter : kFilters)
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", filter);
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
            MESSAGE("Filter ", filter, ": changes of at most ", largest, " in a frame");
            CHECK(jumps == 0);
            for (const std::uint32_t count : used)
            {
                CHECK(count > 0);
            }
            // Out of the last one there is light.
            CHECK(std::ranges::all_of(previous, [](const Result& result) { return result.visibility == 1.0f; }));
        }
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
        // High over the first two groups, with a wide penumbra: what PCSS knows of each tile of the maps has to follow it.
        const glm::dvec3 toLight = -glm::normalize(glm::dvec3(f.scene.directionalLights[0].direction));
        f.scene.directionalLights[0].angularRadius = 0.0095f;
        const std::size_t high = f.scene.meshes.size();
        renderer::MeshProxy& bar = f.AddInstance(f.scene.meshes[1].mesh, f.scene.materials[0], glm::dvec3(0.0));
        bar.world.m_scale = {0.5, 0.1, 4.0};
        std::uint32_t inPenumbra = 0;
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
            f.scene.meshes[high].world.m_position =
                f.GetPoints(i % 2 == 0 ? 0 : 1)[0].position + toLight * 30.0 + glm::dvec3(0.2 * i, 0.0, 0.0);
            const std::vector<Result> with = evaluate(true);
            const std::vector<Result> without = evaluate(false);
            for (std::size_t point = 0; point < with.size(); ++point)
            {
                changes += std::abs(with[point].visibility - without[point].visibility) > kTolerance ? 1u : 0u;
                inPenumbra += with[point].visibility > 0.1f && with[point].visibility < 0.9f ? 1u : 0u;
            }
        }
        CHECK(changes == 0);
        CHECK(inPenumbra > 5000);
    });
}

TEST_CASE("Shadow stability: PCSS after another filter, the same as from the start")
{
    // The others do not compute the ceilings of the maps, and the maps that are kept have none until PCSS asks for them.
    RunValidated([](rhi::Device& device) {
        StabilityFixture f(device, {0.0, 0.0, 0.0});
        f.scene.meshes.back().isMovable = true;
        const std::vector<Result> first = f.Evaluate(f.points);
        {
            const ScopedCVar hard("r.Shadows.Filter", 0);
            f.MoveTo({30.0, 0.0, 0.0}); // Every map is drawn again.
            f.Evaluate(f.points);
            f.MoveTo(glm::dvec3(0.0));
            f.Evaluate(f.points);
        }
        const std::vector<Result> again = f.Evaluate(f.points);
        std::uint32_t changes = 0;
        for (std::size_t point = 0; point < again.size(); ++point)
        {
            changes += std::abs(again[point].visibility - first[point].visibility) > kTolerance ? 1u : 0u;
        }
        CHECK(changes == 0);
    });
}

TEST_CASE("Shadow stability: the edges advance without going back while the light turns")
{
    // 0.01 degrees in each frame, 36 times faster than the Sun with 60 of them for each second. The texels turn too, so an
    // edge is never drawn twice in the same way. If they turned around the origin of the world, and not around the camera,
    // each point would go back in about half of the frames.
    RunValidated([](rhi::Device& device) {
        // Far from the origin of the world, around which the texels must not turn.
        const glm::dvec3 origin(20000.0, 0.0, -30000.0);
        ShadowFixture f(device);
        f.scene.camera->position = origin;
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        f.AddGround(f.AddMesh("Quad", MeshSource::Quad()), material, 400.0, origin);
        const AssetId box = f.AddMesh("Box", MeshSource::Box());
        struct Edge
        {
            double height;
            double yaw;
            glm::dvec3 center;
        };
        std::vector<Edge> edges;
        for (const double height : {0.4, 3.0, 12.0})
        {
            for (const double yaw : {0.0, 0.3, 0.8})
            {
                const double index = static_cast<double>(edges.size());
                edges.push_back({height, yaw, origin + glm::dvec3(-1.0, 0.0, 1.6 * index - 6.4)});
                f.AddStatic(box, material, edges.back().center + glm::dvec3(0.0, height, 0.0), {0.5, 0.05, 0.5},
                            glm::angleAxis(yaw, glm::dvec3(0.0, 1.0, 0.0)));
            }
        }
        const auto getLight = [](int frame) {
            const double elevation = glm::radians(50.0 - 0.01 * frame);
            return glm::dvec3(std::cos(elevation), std::sin(elevation), 0.0);
        };
        constexpr int kLightFrames = 150;
        // Across the shadow of each one.
        std::vector<Point> points;
        std::vector<std::size_t> owner;
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            const glm::dvec3 toLight = getLight(kLightFrames / 2);
            for (int step = 0; step < 300; ++step)
            {
                for (const double side : {-0.2, 0.0, 0.2})
                {
                    const double along = -1.4 + 2.8 * step / 299.0;
                    glm::dvec3 position = edges[i].center + glm::dvec3(along, 0.0, side);
                    position.x -= edges[i].height * toLight.x / toLight.y;
                    points.push_back({position});
                    owner.push_back(i);
                }
            }
        }
        for (const std::int32_t filter : kFilters)
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", filter);
            std::vector<std::vector<Result>> frames;
            for (int frame = 0; frame < kLightFrames; ++frame)
            {
                f.SetSun(getLight(frame)).angularRadius = static_cast<float>(glm::radians(0.545));
                frames.push_back(f.Evaluate(points));
            }
            for (std::size_t edge = 0; edge < edges.size(); ++edge)
            {
                // The largest change against the direction in which the point ends up, from its best value until then.
                float back = 0.0f;
                float step = 0.0f;
                std::uint32_t moving = 0;
                std::uint32_t reversals = 0; // Of all of them, frames in which one goes back.
                for (std::size_t point = 0; point < points.size(); ++point)
                {
                    const float change = frames.back()[point].visibility - frames.front()[point].visibility;
                    if (owner[point] != edge || std::abs(change) < 0.2f)
                    {
                        continue;
                    }
                    ++moving;
                    const float sign = change > 0.0f ? 1.0f : -1.0f;
                    float best = -2.0f;
                    for (std::size_t frame = 0; frame < frames.size(); ++frame)
                    {
                        const float value = sign * frames[frame][point].visibility;
                        back = std::max(back, best - value);
                        best = std::max(best, value);
                        if (frame > 0)
                        {
                            const float advance = value - sign * frames[frame - 1][point].visibility;
                            step = std::max(step, std::abs(advance));
                            reversals += advance < -2.0f / 255.0f ? 1u : 0u;
                        }
                    }
                }
                MESSAGE("Filter ", filter, ", edge at ", edges[edge].height, " m, turned ", edges[edge].yaw, ": back ",
                        back, ", at most ", step, " in a frame, ", moving, " points that go back ", reversals, " times");
                CHECK(moving > 5);
                if (filter == 0)
                {
                    continue; // Only to compare.
                }
                // An edge is drawn up to half a texel out of its place, which with a radius of 1.5 is a part of the light
                // that is seen, above all if it is aligned with the texels. The slowest ones go forward less than the
                // texels turn, so they go back when they change of texel, and never more often than that. The others, never.
                CHECK(back < (edges[edge].height < 1.0 ? 0.5f : 2.0f / 255.0f));
                CHECK(reversals <= 5 * moving);
            }
        }
    });
}
