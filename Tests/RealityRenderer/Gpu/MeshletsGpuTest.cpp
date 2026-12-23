// The clusters of the meshes, drawn with a continuous level of detail: the same image with mesh shaders and without them,
// whatever is culled, and an error on the screen that r.Mesh.MaxErrorPixels bounds.
#include "../../RealityCore/MemoryLogSink.h"
#include "../../RealityCore/ScopedLogSink.h"
#include "../../RealityCore/TestAssets.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include "Culling/LodMetric.h"

#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Formats/MeshLod.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/DeviceFeature.h>
#include <RealityRenderCore/RDG/RdgGpuTimer.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace reality;
using core::AssetId;
using renderer::GpuCullingStats;
using renderer::LodMetric;
using renderer::SceneDebugView;

namespace
{

constexpr const char* kEnabled = "r.Meshlets.Enabled";
constexpr const char* kMeshShaders = "r.Meshlets.MeshShaders";
constexpr const char* kConeCulling = "r.Meshlets.ConeCulling";
constexpr const char* kMaxError = "r.Mesh.MaxErrorPixels";
constexpr const char* kOcclusion = "r.Culling.Occlusion";

// A mesh that the build cooked, see Tests/AssetCooker/ClusterMeshWriter.cpp.
std::vector<std::byte> ReadMesh(const char* name)
{
    std::ifstream file(std::filesystem::path(REALITY_CLUSTER_MESH_DIR) / name, std::ios::binary);
    const std::vector<char> characters((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const auto bytes = std::as_bytes(std::span(characters));
    return {bytes.begin(), bytes.end()};
}

// Runs a test if there are meshes: the builds without the cooker have none.
template <class Test>
void RunWithMeshes(Test&& test)
{
    if (ReadMesh("Sphere.rmesh").empty())
    {
        MESSAGE("Skipped: this build has no cooked meshes (REALITY_BUILD_COOKER)");
        return;
    }
    RunValidated(test);
}

double GetUnit(std::mt19937& random)
{
    return static_cast<double>(random()) / 4294967295.0 * 2.0 - 1.0;
}

glm::dquat Turn(double yaw, double pitch = 0.0)
{
    return glm::angleAxis(yaw, glm::dvec3(0.0, 1.0, 0.0)) * glm::angleAxis(pitch, glm::dvec3(1.0, 0.0, 0.0));
}

struct ClusterFixture : RendererFixture
{
    explicit ClusterFixture(rhi::Device& usedDevice, std::uint32_t imageSize = 256)
        : RendererFixture(usedDevice, nvrhi::Format::SRGBA8_UNORM, imageSize, imageSize)
    {
    }

    // An instance with a material for each of the two slots of the models.
    renderer::MeshProxy& Add(AssetId mesh, AssetId first, AssetId second, const glm::dvec3& position)
    {
        renderer::MeshProxy& proxy = AddInstance(mesh, first, position);
        scene.materials.push_back(second);
        proxy.materialCount = 2;
        // Of the largest one of the models, which goes from 0 to 4.
        proxy.localBounds = core::Aabb(glm::vec3(-8.0f), glm::vec3(8.0f));
        return proxy;
    }

    void Move(const glm::dvec3& position, const glm::dquat& rotation)
    {
        scene.camera->position = position;
        scene.camera->rotation = rotation;
    }

    // The counters of the current view: they arrive some frames later.
    GpuCullingStats Count()
    {
        for (int i = 0; i < 3; ++i)
        {
            RenderBytes(SceneDebugView::Depth);
        }
        return sceneRenderer->GetStats().culling;
    }
};

// The same scene in two renderers whose frames differ only in a CVar: each one has its history.
struct ClusterPair
{
    ClusterPair(rhi::Device& device, const char* variedCVar, std::uint32_t imageSize = 256)
        : cvar(variedCVar)
        , on(device, imageSize)
        , off(device, imageSize)
    {
    }

    template <class Function>
    void ForBoth(Function&& function)
    {
        function(on);
        function(off);
    }

    // A frame of both. Whether they are the same.
    bool Render(SceneDebugView view)
    {
        std::vector<std::byte> images[2];
        {
            const ScopedCVar value(cvar, true);
            images[0] = on.RenderBytes(view);
        }
        {
            const ScopedCVar value(cvar, false);
            images[1] = off.RenderBytes(view);
        }
        return images[0] == images[1];
    }

    const char* cvar;
    ClusterFixture on;
    ClusterFixture off;
};

// Every pipeline: opaque, masked, two-sided and mirrored; with scales that are not uniform, meshes without clusters,
// materials that blend and selected objects.
void AddCrowd(ClusterFixture& f, int count)
{
    const std::array<AssetId, 4> meshes{
        f.AddMesh("Sphere", ReadMesh("Sphere.rmesh")), f.AddMesh("Cube", ReadMesh("Cube.rmesh")),
        f.AddMesh("Grid", ReadMesh("Grid.rmesh")), f.AddMesh("Plain", MeshSource::Sphere(12))};
    const std::array<std::array<std::uint8_t, 4>, 4> texels{
        {{255, 255, 255, 255}, {255, 255, 255, 0}, {255, 255, 255, 0}, {255, 255, 255, 255}}};
    const AssetId holes = f.AddTexture("Holes", 2, 2, texels);
    std::vector<AssetId> materials;
    for (int i = 0; i < 8; ++i)
    {
        MaterialBuilder builder;
        builder.Parameter("BaseColorFactor", {0.1f * static_cast<float>(i + 1), i % 2 == 0 ? 0.9f : 0.2f, 0.5f, 1.0f});
        if (i % 4 == 1)
        {
            builder.TwoSided();
        }
        if (i == 2 || i == 5)
        {
            builder.Blend(core::MaterialBlendMode::Masked).Texture("BaseColorTexture", holes);
        }
        if (i == 7)
        {
            builder.Blend(core::MaterialBlendMode::Blend);
        }
        materials.push_back(f.AddMaterial("Material" + std::to_string(i), builder));
    }
    std::mt19937 random(5);
    for (int i = 0; i < count; ++i)
    {
        const double x = GetUnit(random) * 15.0;
        const double y = GetUnit(random) * 15.0;
        const double z = GetUnit(random) * 15.0;
        renderer::MeshProxy& proxy =
            f.Add(meshes[random() % 4], materials[random() % 8], materials[random() % 8], {x, y, z});
        proxy.world.m_rotation = Turn(GetUnit(random) * 3.0, GetUnit(random) * 3.0);
        const double scale = 0.8 + 0.5 * GetUnit(random);
        proxy.world.m_scale = {scale, i % 3 == 0 ? -scale : scale, i % 4 == 0 ? scale * 2.5 : scale};
        proxy.isSelected = i % 50 == 1;
    }
    f.scene.environment.emplace().intensity = 1.0f;
    f.scene.directionalLights.emplace_back();
}

// Frames of a pair along a path with slow and fast parts and jumps. Returns how many are different.
std::uint32_t CountDifferent(ClusterPair& pair, int steps)
{
    std::uint32_t different = 0;
    std::mt19937 random(9);
    glm::dvec3 position(0.0, 0.0, 18.0);
    double yaw = 0.0;
    for (int i = 0; i < steps; ++i)
    {
        if (i % 6 == 5)
        {
            const double x = GetUnit(random) * 18.0;
            const double z = GetUnit(random) * 18.0;
            position = {x, 2.0, z};
            yaw = GetUnit(random) * 3.1;
        }
        else
        {
            position += glm::dvec3(0.05 * i, 0.0, -0.1);
            yaw += i % 2 == 0 ? 0.01 : 0.2;
        }
        pair.ForBoth([&](ClusterFixture& f) { f.Move(position, Turn(yaw, 0.2 * std::sin(yaw))); });
        for (const SceneDebugView view : {SceneDebugView::None, SceneDebugView::Depth, SceneDebugView::Normal,
                                          SceneDebugView::BaseColor})
        {
            different += pair.Render(view) ? 0u : 1u;
            const GpuCullingStats& stats = pair.on.sceneRenderer->GetStats().culling;
            CHECK(stats.clusters == stats.culledClusters + stats.occludedClusters + stats.visibleClusters);
            CHECK(stats.droppedItems == 0);
        }
    }
    return different;
}

float GetMilliseconds(const rendercore::RdgGpuTimer& timer, std::string& text)
{
    float total = 0.0f;
    std::vector<std::pair<std::string, float>> groups;
    for (const rendercore::RdgGroupTiming& group : timer.GetTimings())
    {
        total += group.milliseconds;
        const auto found = std::ranges::find(groups, std::string(group.name), &std::pair<std::string, float>::first);
        if (found != groups.end())
        {
            found->second += group.milliseconds;
        }
        else
        {
            groups.emplace_back(group.name, group.milliseconds);
        }
    }
    for (const auto& [name, milliseconds] : groups)
    {
        if (milliseconds >= 0.01f)
        {
            text += name + " " + std::to_string(milliseconds) + ", ";
        }
    }
    return total;
}

} // namespace

TEST_CASE("Meshlets: the image is the same with mesh shaders and with the index buffer")
{
    RunWithMeshes([](rhi::Device& device) {
        if (!device.GetCaps().Has(rhi::DeviceFeature::MeshShader))
        {
            MESSAGE("Skipped: the device has no mesh shaders");
            return;
        }
        ClusterPair pair(device, kMeshShaders);
        pair.ForBoth([](ClusterFixture& f) { AddCrowd(f, 400); });
        for (const float error : {1.0f, 6.0f})
        {
            CAPTURE(error);
            const ScopedCVar maxError(kMaxError, error);
            CHECK(CountDifferent(pair, 18) == 0);
            const GpuCullingStats with = pair.on.sceneRenderer->GetStats().culling;
            CHECK(with == pair.off.sceneRenderer->GetStats().culling);
            CHECK(with.visibleClusters > 0);
            MESSAGE("error " << error << ": " << with.visibleClusters << " clusters drawn of " << with.clusters << ", "
                             << with.occludedClusters << " hidden");
        }
    });
}

TEST_CASE("Meshlets: the culling of clusters does not change the image")
{
    RunWithMeshes([](rhi::Device& device) {
        const char* cvar = nullptr;
        bool isMeshShader = true;
        SUBCASE("occlusion") { cvar = kOcclusion; }
        SUBCASE("cone") { cvar = kConeCulling; }
        SUBCASE("frustum") { cvar = "r.Culling.Frustum"; }
        SUBCASE("occlusion, without mesh shaders")
        {
            cvar = kOcclusion;
            isMeshShader = false;
        }
        CAPTURE(std::string(cvar));
        const ScopedCVar backend(kMeshShaders, isMeshShader);
        ClusterPair pair(device, cvar);
        pair.ForBoth([](ClusterFixture& f) { AddCrowd(f, 400); });
        CHECK(CountDifferent(pair, 24) == 0);

        // From outside of the crowd it does cull something.
        pair.ForBoth([](ClusterFixture& f) { f.Move({0.0, 0.0, 14.0}, Turn(0.0)); });
        for (int i = 0; i < 3; ++i)
        {
            CHECK(pair.Render(SceneDebugView::Depth));
        }
        const GpuCullingStats with = pair.on.sceneRenderer->GetStats().culling;
        const GpuCullingStats without = pair.off.sceneRenderer->GetStats().culling;
        CHECK(with.visibleClusters < without.visibleClusters);
        CHECK(with.triangles < without.triangles);
        MESSAGE(std::string(cvar) << ": " << with.visibleClusters << " clusters instead of " << without.visibleClusters);
    });
}

TEST_CASE("Meshlets: a device without mesh shaders draws the same")
{
    // One after another: there is only one device at a time.
    std::vector<std::vector<std::byte>> images[2];
    for (const bool isDisabled : {false, true})
    {
        const ScopedCVar disabled("r.Device.DisabledFeatures", std::string(isDisabled ? "MeshShader" : ""));
        RunWithMeshes([&](rhi::Device& device) {
            CHECK((!isDisabled || !device.GetCaps().Has(rhi::DeviceFeature::MeshShader)));
            ClusterFixture f(device);
            AddCrowd(f, 200);
            for (int i = 0; i < 6; ++i)
            {
                f.Move({0.0, 1.0, 16.0 - 2.0 * i}, Turn(0.2 * i));
                images[isDisabled ? 1 : 0].push_back(f.RenderBytes(SceneDebugView::None));
            }
            CHECK(f.sceneRenderer->GetStats().culling.visibleClusters > 0);
        });
    }
    CHECK((images[0] == images[1]));
}

TEST_CASE("Meshlets: the GPU chooses exactly the clusters that the metric says")
{
    RunWithMeshes([](rhi::Device& device) {
        const ScopedCVar frustum("r.Culling.Frustum", false);
        const ScopedCVar occlusion(kOcclusion, false);
        const ScopedCVar cone(kConeCulling, false);
        for (const char* name : {"Sphere.rmesh", "Cube.rmesh", "Grid.rmesh"})
        {
            CAPTURE(std::string(name));
            const std::vector<std::byte> bytes = ReadMesh(name);
            const core::AssetBuffer file = AssetImage::ToBuffer(bytes);
            core::MeshView view;
            REQUIRE(core::MeshView::Open(file.GetBytes(), view) == core::AssetReadResult::Success);
            const core::MeshClusterStreams& streams = view.GetClusters();
            REQUIRE_FALSE(streams.IsEmpty());

            ClusterFixture f(device);
            const AssetId material = f.AddMaterial("Material", MaterialBuilder());
            f.Add(f.AddMesh("Mesh", bytes), material, material, {0.0, 0.0, 0.0});
            std::uint32_t mixtures = 0;
            for (const float error : {0.5f, 1.0f, 4.0f, 20.0f})
            {
                const ScopedCVar maxError(kMaxError, error);
                for (const double distance : {1.3, 2.0, 5.0, 20.0, 100.0, 3000.0})
                {
                    CAPTURE(error);
                    CAPTURE(distance);
                    f.Move({0.0, 0.0, distance}, Turn(0.0));
                    const float scale = LodMetric::GetErrorScale(f.scene.camera->projection, 256, error);
                    const auto isAcceptable = [&](const float (&center)[3], float radius, float clusterError) {
                        const glm::vec3 relative(center[0], center[1], center[2] - static_cast<float>(distance));
                        return LodMetric::IsAcceptable(
                            clusterError, 1.0f, scale,
                            LodMetric::GetDistance(relative, radius, SceneFixture::kNear));
                    };
                    std::uint32_t expected = 0;
                    std::uint32_t triangles = 0;
                    std::uint32_t levels = 0;
                    for (const core::MeshCluster& cluster : streams.m_clusters)
                    {
                        const core::MeshClusterGroup& group = streams.m_groups[cluster.m_group];
                        if (isAcceptable(cluster.m_lodCenter, cluster.m_lodRadius, cluster.m_lodError)
                            && !isAcceptable(group.m_center, group.m_radius, group.m_parentError))
                        {
                            ++expected;
                            triangles += cluster.m_triangleCount;
                            levels |= 1u << cluster.m_level;
                        }
                    }
                    const GpuCullingStats stats = f.Count();
                    CHECK(stats.clusters == expected);
                    CHECK(stats.visibleClusters == expected);
                    CHECK(stats.triangles == triangles);
                    mixtures += (levels & (levels - 1)) != 0 ? 1u : 0u;
                }
            }
            MESSAGE(std::string(name) << ": " << mixtures << " of 24 views mix levels");
            // The flat faces of the cube lose nothing when they are simplified: all the levels have the same error.
            CHECK((mixtures > 0 || std::string(name) == "Cube.rmesh"));
        }
    });
}

TEST_CASE("Meshlets: the error on the screen is the one of r.Mesh.MaxErrorPixels, and there are no cracks")
{
    RunWithMeshes([](rhi::Device& device) {
        constexpr std::uint32_t kSize = 512;
        ClusterFixture f(device, kSize);
        const AssetId material = f.AddMaterial(
            "White", MaterialBuilder().Parameter("BaseColorFactor", {1.0f, 1.0f, 1.0f, 1.0f}));
        f.Add(f.AddMesh("Sphere", ReadMesh("Sphere.rmesh")), material, material, {});
        // Near enough to see several levels at once, without cutting the sphere.
        f.scene.camera->nearPlane = f.scene.camera->projection[3][2] = 0.05f;
        // The triangles of the choice, and not those that the culling leaves: a group with less detail is larger.
        const ScopedCVar cone(kConeCulling, false);
        const ScopedCVar frustum("r.Culling.Frustum", false);
        const ScopedCVar occlusion(kOcclusion, false);
        for (const double distance : {1.3, 1.6, 2.5, 6.0})
        {
            CAPTURE(distance);
            f.Move({0.1, 0.2, distance}, Turn(0.05));
            Image reference;
            {
                const ScopedCVar lod("r.Mesh.Lod", std::int32_t{0}); // The original geometry, without clusters.
                reference = f.Render(SceneDebugView::BaseColor);
            }
            const auto isCovered = [](const Image& image, std::uint32_t x, std::uint32_t y) {
                return image.At(x, y)[0] > 128;
            };
            std::uint32_t lastTriangles = std::numeric_limits<std::uint32_t>::max();
            for (const float error : {0.5f, 1.0f, 2.0f, 4.0f, 16.0f})
            {
                CAPTURE(error);
                const ScopedCVar maxError(kMaxError, error);
                const GpuCullingStats stats = f.Count();
                const Image image = f.Render(SceneDebugView::BaseColor);
                // Each pixel that differs must have, not farther than the error, one of the reference like it. A crack
                // would leave holes in the middle.
                std::uint32_t differentPixels = 0;
                std::uint32_t farthest = 0; // Pixels.
                for (std::uint32_t y = 0; y < kSize; ++y)
                {
                    for (std::uint32_t x = 0; x < kSize; ++x)
                    {
                        const bool value = isCovered(image, x, y);
                        if (value == isCovered(reference, x, y))
                        {
                            continue;
                        }
                        ++differentPixels;
                        double nearest = 1.0e9;
                        const int reach = 40;
                        for (int dy = -reach; dy <= reach; ++dy)
                        {
                            for (int dx = -reach; dx <= reach; ++dx)
                            {
                                const int px = static_cast<int>(x) + dx;
                                const int py = static_cast<int>(y) + dy;
                                if (px >= 0 && py >= 0 && px < static_cast<int>(kSize) && py < static_cast<int>(kSize)
                                    && isCovered(reference, static_cast<std::uint32_t>(px),
                                                 static_cast<std::uint32_t>(py))
                                        == value)
                                {
                                    nearest = std::min(nearest, std::hypot(dx, dy));
                                }
                            }
                        }
                        farthest = std::max(farthest, static_cast<std::uint32_t>(std::ceil(nearest)));
                    }
                }
                // One pixel more: the centers of the pixels on both sides of an edge.
                CHECK(static_cast<float>(farthest) <= std::ceil(error) + 1.0f);
                CHECK(stats.triangles <= lastTriangles);
                lastTriangles = stats.triangles;
                MESSAGE("distance " << distance << ", error " << error << ": " << stats.triangles << " triangles, "
                                    << differentPixels << " pixels differ, up to " << farthest << " pixels away");
            }
        }
    });
}

TEST_CASE("Meshlets: they are not used with a fixed LOD, on the CPU, nor when they are disabled")
{
    RunWithMeshes([](rhi::Device& device) {
        ClusterFixture f(device);
        AddCrowd(f, 100);
        f.Move({0.0, 0.0, 14.0}, Turn(0.0));
        CHECK(f.Count().clusters > 0);
        {
            const ScopedCVar enabled(kEnabled, false);
            CHECK(f.Count().clusters == 0);
            CHECK(f.Count().visibleInstances > 0);
        }
        {
            const ScopedCVar lod("r.Mesh.Lod", std::int32_t{1});
            CHECK(f.Count().clusters == 0);
        }
        {
            const ScopedCVar cpu("r.Culling.OnCpu", true);
            CHECK(f.Count().clusters == 0);
        }
        CHECK(f.Count().clusters > 0);
        // Without the meshes that have them, the renderer goes back to the LODs.
        for (const char* name : {"Sphere.rmesh", "Cube.rmesh", "Grid.rmesh"})
        {
            f.scene.assets.releasedMeshes.push_back(AssetId::FromPath(name));
        }
        const GpuCullingStats stats = f.Count();
        CHECK(stats.clusters == 0);
        CHECK(stats.triangles > 0);
    });
}

TEST_CASE("Meshlets: what does not fit in the lists is counted, and nothing else happens")
{
    RunWithMeshes([](rhi::Device& device) {
        const auto log = std::make_shared<MemoryLogSink>();
        const ScopedLogSink scopedLog(log);
        for (const bool isMeshShader : {true, false})
        {
            const ScopedCVar backend(kMeshShaders, isMeshShader);
            for (const char* name : {"r.Meshlets.MaxNodes", "r.Meshlets.MaxCandidates", "r.Meshlets.MaxVisible",
                                     "r.Meshlets.MaxTriangles"})
            {
                CAPTURE(isMeshShader);
                CAPTURE(std::string(name));
                ClusterFixture f(device);
                AddCrowd(f, 200);
                f.Move({0.0, 0.0, 14.0}, Turn(0.0));
                const ScopedCVar maxError(kMaxError, 0.5f);
                for (const std::int32_t capacity : {-5, 64, 100})
                {
                    CAPTURE(capacity);
                    const ScopedCVar limit(name, capacity);
                    const GpuCullingStats stats = f.Count();
                    // Without mesh shaders in the device, both turns use the index buffer.
                    const bool hasMeshPath = isMeshShader && device.GetCaps().Has(rhi::DeviceFeature::MeshShader);
                    const bool isUsed = !hasMeshPath || std::string(name) != "r.Meshlets.MaxTriangles";
                    CHECK((stats.droppedItems != 0) == isUsed);
                }
                CHECK(f.Count().droppedItems == 0);
            }
        }
        CHECK(std::ranges::any_of(log->m_entries, [](const MemoryLogSink::Entry& entry) {
            return entry.m_level == core::LogLevel::Warning
                && entry.m_message.find("r.Meshlets.MaxNodes") != std::string::npos;
        }));
    });
}

TEST_CASE("Meshlets: the time of the GPU with 1000 spheres of 76800 triangles at 1920x1080")
{
    RunWithMeshes([](rhi::Device& device) {
        RendererFixture f(device);
        f.scene.camera->extent = {1920, 1080};
        f.scene.camera->projection[0][0] = 1080.0f / 1920.0f;
        const AssetId sphere = f.AddMesh("Sphere", ReadMesh("Sphere.rmesh"));
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        std::mt19937 random(2);
        for (int i = 0; i < 1000; ++i)
        {
            const double x = GetUnit(random) * 25.0;
            const double y = GetUnit(random) * 15.0;
            f.AddInstance(sphere, material, {x, y, -3.0 + GetUnit(random) * 25.0 - 25.0});
        }
        const ScopedCVar timings("r.RDG.GpuTimings", true);
        rendercore::RdgGpuTimer timer(device);
        rendercore::RdgExecutor executor(device, f.pool, &timer);
        f.usedExecutor = &executor;
        struct Mode
        {
            const char* name;
            bool isEnabled;
            bool isMeshShader;
            std::int32_t lod;
        };
        for (const Mode& mode : {Mode{"LOD 0", false, false, 0}, Mode{"LODs", false, false, -1},
                                 Mode{"clusters, mesh shaders", true, true, -1},
                                 Mode{"clusters, index buffer", true, false, -1}})
        {
            const ScopedCVar enabled(kEnabled, mode.isEnabled);
            const ScopedCVar meshShaders(kMeshShaders, mode.isMeshShader);
            const ScopedCVar lod("r.Mesh.Lod", mode.lod);
            for (int i = 0; i < 8; ++i)
            {
                f.scene.camera->rotation = Turn(0.005 * i);
                f.RenderBytes(SceneDebugView::None);
            }
            const GpuCullingStats& stats = f.sceneRenderer->GetStats().culling;
            std::string text;
            const float total = GetMilliseconds(timer, text);
            MESSAGE(std::string(mode.name) << ": " << total << " ms, " << stats.triangles << " triangles, " << stats.visibleClusters
                              << " clusters. " << text);
            // The times of a portability implementation are approximate, and may be 0: see RdgGpuTimer.
            const bool isTimed = total > 0.0f || device.GetCaps().isPortabilitySubset;
            CHECK(isTimed);
            CHECK(stats.droppedItems == 0);
            CHECK((stats.visibleClusters != 0) == mode.isEnabled);
        }
    });
}
