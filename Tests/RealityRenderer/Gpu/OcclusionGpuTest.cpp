// The pyramid of depth and the occlusion culling in two passes: the image must be the one without it, whatever the camera
// and the objects do.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include "Hzb/HzbPass.h"
#include "Hzb/HzbView.h"
#include "RendererContext.h"

#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgGpuTimer.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderer/Scene/RelativeCamera.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace reality;
using core::AssetId;
using rendercore::RdgAccess;
using rendercore::RdgLoad;
using renderer::GpuCullingStats;
using renderer::HzbPass;
using renderer::SceneDebugView;

namespace
{

constexpr const char* kOcclusion = "r.Culling.Occlusion";

double GetUnit(std::mt19937& random)
{
    return static_cast<double>(random()) / 4294967295.0 * 2.0 - 1.0;
}

// The same scene in two renderers, one with occlusion culling and another one without it: each one has its history.
struct OcclusionPair
{
    OcclusionPair(rhi::Device& device, std::uint32_t outputSize, std::uint32_t imageSize)
        : with(device, nvrhi::Format::SRGBA8_UNORM, outputSize, imageSize)
        , without(device, nvrhi::Format::SRGBA8_UNORM, outputSize, imageSize)
    {
    }

    template <class Function>
    void ForBoth(Function&& function)
    {
        function(with);
        function(without);
    }

    // A frame of both. Whether they are the same.
    bool Render(SceneDebugView view)
    {
        std::vector<std::byte> images[2];
        {
            const ScopedCVar occlusion(kOcclusion, true);
            images[0] = with.RenderBytes(view);
        }
        {
            const ScopedCVar occlusion(kOcclusion, false);
            images[1] = without.RenderBytes(view);
        }
        return images[0] == images[1];
    }

    // Of the frame before the last one, which is what the CPU knows.
    const GpuCullingStats& GetStats() const { return with.sceneRenderer->GetStats().culling; }

    RendererFixture with;
    RendererFixture without;
};

// Boxes, spheres and walls, one behind another: from anywhere most of them are hidden.
void AddCrowd(RendererFixture& f, int count)
{
    const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(12));
    const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
    std::vector<AssetId> materials;
    for (int i = 0; i < 6; ++i)
    {
        MaterialBuilder builder;
        builder.Parameter("BaseColorFactor", {0.15f * static_cast<float>(i + 1), i % 2 == 0 ? 0.9f : 0.2f, 0.5f, 1.0f});
        if (i % 3 == 1)
        {
            builder.TwoSided();
        }
        if (i % 3 == 2)
        {
            builder.Blend(core::MaterialBlendMode::Masked);
        }
        materials.push_back(f.AddMaterial("Material" + std::to_string(i), builder));
    }
    std::mt19937 random(5);
    for (int i = 0; i < count; ++i)
    {
        const double x = GetUnit(random) * 30.0;
        const double y = GetUnit(random) * 30.0;
        const double z = GetUnit(random) * 30.0;
        const bool isWall = i % 40 == 0;
        renderer::MeshProxy& proxy = f.AddInstance(isWall || i % 5 == 0 ? quad : sphere, materials[random() % 6], {x, y, z});
        const double angle = GetUnit(random) * 3.0;
        const double axis = GetUnit(random);
        proxy.world.m_rotation = glm::angleAxis(angle, glm::normalize(glm::dvec3(axis, 1.0, 0.1)));
        const double scale = isWall ? 9.0 : 0.6 + 0.4 * GetUnit(random);
        proxy.world.m_scale = {scale, i % 7 == 0 ? -scale : scale, scale};
        proxy.isSelected = i % 200 == 1;
    }
    f.scene.environment.emplace().intensity = 1.0f;
    f.scene.directionalLights.emplace_back();
}

glm::dquat Turn(double yaw, double pitch = 0.0)
{
    return glm::angleAxis(yaw, glm::dvec3(0.0, 1.0, 0.0)) * glm::angleAxis(pitch, glm::dvec3(1.0, 0.0, 0.0));
}

} // namespace

TEST_CASE("HZB: every mip has the farthest depth of its pixels")
{
    RunValidated([](rhi::Device& device) {
        SceneFixture f(device);
        rendercore::BindingSetCache bindingSets(device);
        const renderer::RendererContext context{device, f.pipelines, *f.tables, f.samplers, bindingSets};
        const auto hzb = HzbPass::Create(context);
        REQUIRE(hzb);
        std::mt19937 random(7);
        const renderer::RelativeCamera camera;
        for (const rhi::Extent2D extent : {rhi::Extent2D{64, 64}, rhi::Extent2D{1, 1}, rhi::Extent2D{3, 5},
                                           rhi::Extent2D{100, 37}, rhi::Extent2D{257, 130}, rhi::Extent2D{33, 700},
                                           rhi::Extent2D{640, 1}, rhi::Extent2D{639, 1}})
        {
            CAPTURE(extent.width);
            CAPTURE(extent.height);
            std::vector<float> depths(std::size_t{extent.width} * extent.height);
            std::ranges::generate(depths, [&] { return static_cast<float>(random() % 65536) / 65536.0f; });
            const nvrhi::TextureHandle source = f.CreateTarget(extent, nvrhi::Format::R32_FLOAT);
            const std::uint32_t mipCount = HzbPass::GetMipCount(extent);
            std::vector<std::unique_ptr<rhi::TextureReadback>> copies;
            std::vector<std::vector<std::byte>> none;
            f.RunFrame(
                {},
                [&](rendercore::RenderGraph& graph) {
                    bindingSets.BeginFrame();
                    const auto depth = graph.ImportTexture("Depth", *source);
                    graph.AddPass("Upload", rendercore::RdgPassKind::Copy)
                        .Write(depth, RdgAccess::CopyWrite, RdgLoad::Discard)
                        .Execute([&depths, depth, extent](const rendercore::RdgPassContext& pass) {
                            pass.GetCommandList().writeTexture(&pass.GetTexture(depth), 0, 0, depths.data(),
                                                               std::size_t{extent.width} * sizeof(float));
                        });
                    REQUIRE(hzb->BeginFrame(graph, camera, extent));
                    CHECK_FALSE(hzb->GetPrevious().IsValid()); // Another size.
                    const renderer::HzbView view = hzb->AddPasses(graph, depth);
                    REQUIRE(view.IsValid());
                    graph.AddPass("CopyOut", rendercore::RdgPassKind::Copy)
                        .Read(view.texture, RdgAccess::CopyRead)
                        .Flags(rendercore::RdgPassFlags::NeverCull)
                        .Execute([&, view](const rendercore::RdgPassContext& pass) {
                            for (std::uint32_t mip = 0; mip < mipCount; ++mip)
                            {
                                copies.push_back(std::make_unique<rhi::TextureReadback>(device));
                                CHECK(copies.back()->Record(pass.GetCommandList(), pass.GetTexture(view.texture),
                                                            nvrhi::TextureSlice().setMipLevel(mip)));
                            }
                        });
                },
                {}, none);

            const rhi::Extent2D size = HzbPass::GetExtent(extent);
            REQUIRE(copies.size() == mipCount);
            for (std::uint32_t mip = 0; mip < mipCount; ++mip)
            {
                CAPTURE(mip);
                const std::uint32_t width = std::max(size.width >> mip, 1u);
                const std::uint32_t height = std::max(size.height >> mip, 1u);
                std::vector<float> expected(std::size_t{width} * height, 1.0f);
                for (std::uint32_t y = 0; y < extent.height; ++y)
                {
                    for (std::uint32_t x = 0; x < extent.width; ++x)
                    {
                        float& texel = expected[std::size_t{y >> (mip + 1)} * width + (x >> (mip + 1))];
                        texel = std::min(texel, depths[std::size_t{y} * extent.width + x]);
                    }
                }
                copies[mip]->MarkSubmitted(nvrhi::CommandQueue::Graphics);
                REQUIRE(device.WaitIdle());
                std::vector<float> values(expected.size());
                REQUIRE(copies[mip]->GetLayout().GetByteSize() == values.size() * sizeof(float));
                REQUIRE(copies[mip]->Read(std::as_writable_bytes(std::span(values))));
                CHECK((values == expected));
            }
        }
    });
}

TEST_CASE("Occlusion: what is behind a wall is hidden, what is in front of it or beside it is not")
{
    RunValidated([](rhi::Device& device) {
        OcclusionPair pair(device, 128, 128);
        pair.ForBoth([](RendererFixture& f) {
            const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
            const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(8));
            const AssetId wall = f.AddMaterial("Wall", MaterialBuilder());
            const AssetId red =
                f.AddMaterial("Red", MaterialBuilder().Parameter("BaseColorFactor", {1.0f, 0.0f, 0.0f, 1.0f}));
            f.AddInstance(quad, wall, {-10.0, 0.0, -20.0}).world.m_scale = {10.0, 20.0, 1.0}; // The left half.
            for (int i = 0; i < 6; ++i)
            {
                const double y = 2.5 * i - 6.0;
                f.AddInstance(sphere, red, {-8.0, y, -30.0}); // Behind: hidden.
                f.AddInstance(sphere, red, {-8.0, y, -15.0}); // In front.
                f.AddInstance(sphere, red, {8.0, y, -30.0}); // Behind, but beside.
                f.AddInstance(sphere, red, {0.0, y, -30.0}); // Half of it.
            }
        });
        CHECK(pair.Render(SceneDebugView::BaseColor)); // Without a previous frame.
        CHECK(pair.Render(SceneDebugView::BaseColor));
        CHECK(pair.GetStats() == GpuCullingStats{.instances = 25, .visibleInstances = 25,
                                                 .triangles = pair.GetStats().triangles});
        CHECK(pair.Render(SceneDebugView::BaseColor));
        CHECK(pair.GetStats().instances == 25);
        CHECK(pair.GetStats().occludedInstances == 6);
        CHECK(pair.GetStats().visibleInstances == 19);
        CHECK(pair.GetStats().GetOccludedPercent() == doctest::Approx(24.0));

        // The wall goes away: the same frame shows what it hid.
        pair.ForBoth([](RendererFixture& f) { f.scene.meshes[0].world.m_position.y = 500.0; });
        CHECK(pair.Render(SceneDebugView::BaseColor));
        CHECK(pair.Render(SceneDebugView::BaseColor));
        CHECK(pair.GetStats().occludedInstances == 0);
        CHECK(pair.GetStats().frustumCulledInstances == 1);
        CHECK(pair.GetStats().visibleInstances == 24);
        // And back.
        pair.ForBoth([](RendererFixture& f) { f.scene.meshes[0].world.m_position.y = 0.0; });
        CHECK(pair.Render(SceneDebugView::BaseColor));
        CHECK(pair.Render(SceneDebugView::BaseColor));
        // In the frame of its return only the wall is new, and the second pass already saw it or not: never wrong.
        CHECK(pair.Render(SceneDebugView::BaseColor));
        CHECK(pair.GetStats().occludedInstances == 6);
    });
}

TEST_CASE("Occlusion: the image is the one without it while the camera turns, jumps and changes")
{
    RunValidated([](rhi::Device& device) {
        OcclusionPair pair(device, 200, 200);
        pair.ForBoth([](RendererFixture& f) { AddCrowd(f, 3000); });
        std::uint32_t mostOccluded = 0;
        std::uint32_t frames = 0;
        std::uint32_t wrong = 0;
        const auto render = [&] {
            for (const SceneDebugView view : {SceneDebugView::None, SceneDebugView::Depth, SceneDebugView::Normal})
            {
                // Each view is a frame: the first one is what the change left.
                wrong += pair.Render(view) ? 0u : 1u;
                ++frames;
                const GpuCullingStats& stats = pair.GetStats();
                CHECK(stats.instances
                      == stats.frustumCulledInstances + stats.occludedInstances + stats.visibleInstances);
                CHECK(stats.droppedItems == 0);
                mostOccluded = std::max(mostOccluded, stats.occludedInstances);
            }
        };
        const auto setCamera = [&](const glm::dvec3& position, const glm::dquat& rotation) {
            pair.ForBoth([&](RendererFixture& f) {
                f.scene.camera->position = position;
                f.scene.camera->rotation = rotation;
            });
        };

        SUBCASE("slow and fast turns")
        {
            double yaw = 0.0;
            for (int i = 0; i < 24; ++i)
            {
                yaw += i < 8 ? 0.01 : i < 16 ? 0.2 : 1.3;
                setCamera({0.5, 0.0, 0.0}, Turn(yaw, 0.3 * std::sin(yaw)));
                render();
            }
        }
        SUBCASE("moves and jumps")
        {
            std::mt19937 random(9);
            for (int i = 0; i < 24; ++i)
            {
                const double x = GetUnit(random) * 40.0;
                const double y = GetUnit(random) * 10.0;
                const double z = GetUnit(random) * 40.0;
                const double yaw = GetUnit(random) * 3.1;
                const bool isJump = i % 2 == 0;
                setCamera(isJump ? glm::dvec3(x, y, z)
                                 : pair.with.scene.camera->position + glm::dvec3(0.3, 0.0, -0.2),
                          isJump ? Turn(yaw) : pair.with.scene.camera->rotation);
                render();
            }
        }
        SUBCASE("sizes, lenses and near planes")
        {
            const std::array<rhi::Extent2D, 7> extents{{{200, 200}, {131, 77}, {130, 77}, {1, 1}, {513, 40}, {40, 300},
                                                         {200, 200}}};
            for (std::size_t i = 0; i < extents.size() * 2; ++i)
            {
                pair.ForBoth([&](RendererFixture& f) {
                    renderer::CameraProxy& camera = *f.scene.camera;
                    camera.extent = extents[i % extents.size()];
                    camera.projection[0][0] = i % 3 == 0 ? 1.0f : 2.5f;
                    camera.projection[1][1] = i % 4 == 0 ? 3.0f : 0.8f;
                    camera.nearPlane = camera.projection[3][2] = i % 5 == 0 ? 6.0f : 0.1f;
                });
                setCamera({0.0, 1.0, 35.0 - 3.0 * static_cast<double>(i)}, Turn(0.1 * static_cast<double>(i)));
                render();
            }
        }
        SUBCASE("objects that move, come and go")
        {
            std::mt19937 random(31);
            setCamera({0.0, 0.0, 33.0}, Turn(0.0));
            for (int i = 0; i < 20; ++i)
            {
                const std::uint32_t seed = random();
                pair.ForBoth([&](RendererFixture& f) {
                    std::mt19937 same(seed);
                    for (int moved = 0; moved < 500; ++moved)
                    {
                        renderer::MeshProxy& proxy = f.scene.meshes[same() % f.scene.meshes.size()];
                        proxy.world.m_position.x = GetUnit(same) * 30.0;
                        proxy.world.m_position.z = GetUnit(same) * 30.0;
                    }
                    for (int removed = 0; removed < 40; ++removed)
                    {
                        std::swap(f.scene.meshes[same() % f.scene.meshes.size()], f.scene.meshes.back());
                        f.scene.meshes.pop_back();
                    }
                });
                render();
            }
        }
        SUBCASE("occlusion that is turned on and off, and frames without a camera")
        {
            setCamera({0.0, 0.0, 33.0}, Turn(0.0));
            for (int i = 0; i < 6; ++i)
            {
                render();
                {
                    // It draws all of it, and what the HZB had is of an older frame.
                    const ScopedCVar occlusion(kOcclusion, false);
                    pair.with.RenderBytes(SceneDebugView::None);
                }
                setCamera({0.0, 0.0, 33.0 - 8.0 * i}, Turn(0.7 * i));
                CHECK(pair.Render(SceneDebugView::Depth));
                CHECK(pair.GetStats().occludedInstances == 0); // Of the frame without it.
                CHECK(pair.Render(SceneDebugView::Depth));
                CHECK(pair.GetStats().occludedInstances == 0); // The first one with it again has no history.

                const auto camera = pair.with.scene.camera;
                pair.with.scene.camera.reset();
                const ScopedCVar occlusion(kOcclusion, true);
                std::vector<std::vector<std::byte>> none;
                pair.with.RunFrame([&] { CHECK(pair.with.sceneRenderer->ApplyAssets(pair.with.scene.assets)); },
                                   [&](rendercore::RenderGraph& graph) {
                                       CHECK_FALSE(pair.with.sceneRenderer->AddPasses(
                                           graph, pair.with.scene, graph.ImportTexture("Output", *pair.with.target)));
                                   },
                                   {}, none);
                pair.with.scene.camera = camera;
            }
        }
        CHECK(wrong == 0);
        CHECK(mostOccluded > 300);
        MESSAGE(frames << " frames, " << wrong << " different; up to " << mostOccluded << " instances hidden");
    });
}

TEST_CASE("Occlusion: surfaces that touch each other do not hide each other, near and far from the origin")
{
    RunValidated([](rhi::Device& device) {
        OcclusionPair pair(device, 256, 256);
        // A wall of quads, flat: the box of each one has exactly the depth of its neighbors.
        pair.ForBoth([](RendererFixture& f) {
            const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
            std::vector<AssetId> materials;
            for (int i = 0; i < 5; ++i)
            {
                materials.push_back(f.AddMaterial(
                    "Material" + std::to_string(i),
                    MaterialBuilder().Parameter("BaseColorFactor", {0.2f * static_cast<float>(i), 0.5f, 0.3f, 1.0f})));
            }
            for (int y = -20; y < 20; ++y)
            {
                for (int x = -20; x < 20; ++x)
                {
                    f.AddInstance(quad, materials[static_cast<std::size_t>(x * 7 + y * 3 + 200) % 5], {});
                    f.scene.meshes.back().world.m_scale = glm::dvec3(0.25);
                }
            }
        });
        std::uint32_t wrong = 0;
        for (const glm::dvec3& origin : {glm::dvec3(0.0), glm::dvec3(3.0e6, -2.0e5, 7.0e6)})
        {
            for (int i = 0; i < 30; ++i)
            {
                const glm::dquat wall = Turn(0.045 * i, 0.03 * i);
                pair.ForBoth([&](RendererFixture& f) {
                    std::size_t index = 0;
                    for (int y = -20; y < 20; ++y)
                    {
                        for (int x = -20; x < 20; ++x)
                        {
                            renderer::MeshProxy& proxy = f.scene.meshes[index++];
                            proxy.world.m_rotation = wall;
                            proxy.world.m_position = origin + wall * glm::dvec3(0.5 * x, 0.5 * y, 0.0);
                        }
                    }
                    f.scene.camera->position = origin + glm::dvec3(0.1, 0.2, 6.0 + i % 3);
                    f.scene.camera->rotation = Turn(0.02 * (i % 4));
                });
                wrong += pair.Render(SceneDebugView::BaseColor) ? 0u : 1u;
                wrong += pair.Render(SceneDebugView::Depth) ? 0u : 1u;
            }
        }
        CHECK(wrong == 0);
    });
}

TEST_CASE("Occlusion: scenes without anything to draw")
{
    RunValidated([](rhi::Device& device) {
        OcclusionPair pair(device, 64, 64);
        CHECK(pair.Render(SceneDebugView::None));
        CHECK(pair.Render(SceneDebugView::None));
        // Only what blends, which is not drawn but is counted.
        pair.ForBoth([](RendererFixture& f) {
            const AssetId blend = f.AddMaterial("Blend", MaterialBuilder().Blend(core::MaterialBlendMode::Blend));
            f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), blend, {0.0, 0.0, -5.0});
        });
        for (int i = 0; i < 3; ++i)
        {
            CHECK(pair.Render(SceneDebugView::None));
        }
        CHECK(pair.GetStats().visibleInstances == 1);
        // All of it out of the view.
        pair.ForBoth([](RendererFixture& f) { f.scene.meshes[0].world.m_position.z = 5.0; });
        CHECK(pair.Render(SceneDebugView::None));
        CHECK(pair.Render(SceneDebugView::None));
        CHECK(pair.GetStats().frustumCulledInstances == 1);
        pair.ForBoth([](RendererFixture& f) { f.scene.meshes.clear(); });
        CHECK(pair.Render(SceneDebugView::None));
        CHECK(pair.Render(SceneDebugView::None));
        CHECK(pair.GetStats() == GpuCullingStats{});
    });
}

TEST_CASE("Occlusion: the time of the GPU with 100000 instances at 1920x1080")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device, nvrhi::Format::SRGBA8_UNORM, 64, 64);
        f.scene.camera->extent = {1920, 1080};
        const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(24));
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        std::mt19937 random(2);
        for (int i = 0; i < 100000; ++i)
        {
            const double x = GetUnit(random) * 100.0;
            const double y = GetUnit(random) * 100.0;
            f.AddInstance(sphere, material, {x, y, -3.0 + GetUnit(random) * 100.0 - 100.0});
        }
        const ScopedCVar timings("r.RDG.GpuTimings", true);
        rendercore::RdgGpuTimer timer(device);
        rendercore::RdgExecutor executor(device, f.pool, &timer);
        f.usedExecutor = &executor;
        ScopedCVar occlusion(kOcclusion, false);
        for (const bool isOn : {false, true})
        {
            occlusion.Set(isOn);
            for (int i = 0; i < 6; ++i)
            {
                f.scene.camera->rotation = Turn(0.01 * i);
                f.RenderBytes(SceneDebugView::None);
            }
            std::map<std::string, float> milliseconds;
            float total = 0.0f;
            for (const rendercore::RdgGroupTiming& group : timer.GetTimings())
            {
                milliseconds[group.name] += group.milliseconds;
                total += group.milliseconds;
            }
            const GpuCullingStats& stats = f.sceneRenderer->GetStats().culling;
            std::string text;
            for (const char* name : {"InstanceCulling", "DepthPrepass", "HZB", "InstanceCulling.Second",
                                     "DepthPrepass.Second", "GBuffer"})
            {
                text += std::string(name) + " " + std::to_string(milliseconds[name]) + " ms, ";
            }
            MESSAGE("occlusion " << isOn << ": " << text << "total " << total << " ms; " << stats.visibleInstances
                                 << " visible, " << stats.GetOccludedPercent() << " % hidden, " << stats.triangles
                                 << " triangles");
            // The times of a portability implementation are approximate, and may be 0: see RdgGpuTimer.
            const bool isTimed = (milliseconds["HZB"] > 0.0f) == isOn || device.GetCaps().isPortabilitySubset;
            CHECK(isTimed);
            CHECK((stats.occludedInstances > 0) == isOn);
        }
    });
}
