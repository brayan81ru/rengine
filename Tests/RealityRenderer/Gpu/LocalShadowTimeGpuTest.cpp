// What the shadows of the point and spot lights cost at 1920x1080. See docs/architecture/shadows.md.
#include "../../RealityRHI/Gpu/ScopedCVar.h"
#include "RendererFixture.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceDesc.h>
#include <RealityRenderCore/RDG/RdgGpuTimer.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>

using namespace reality;
using core::AssetId;
using renderer::SceneDebugView;

TEST_CASE("Local shadows: the time of the GPU and of the CPU at 1920x1080")
{
    // Without validation: to check a partial copy of the atlas costs it several times what the engine does. The other tests
    // of these shadows have it.
    const ScopedCVar validation("r.Device.Validation", std::int32_t{0});
    const std::unique_ptr<rhi::Device> createdDevice = rhi::Device::Create({});
    REQUIRE(createdDevice);
    rhi::Device& device = *createdDevice;
    {
        constexpr rhi::Extent2D kExtent{1920, 1080};
        RendererFixture f(device, nvrhi::Format::SRGBA8_UNORM, 64, 64);
        f.scene.camera->extent = kExtent;
        f.scene.camera->projection[1][1] = 2.333f; // A lens of 28 mm.
        f.scene.camera->projection[0][0] = 2.333f * 9.0f / 16.0f;
        f.scene.camera->position = {0.0, 3.0, 9.0};
        f.scene.camera->rotation = glm::angleAxis(-0.25, glm::dvec3(1.0, 0.0, 0.0));
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        renderer::MeshProxy& ground = f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), material, glm::dvec3(0.0));
        ground.world.m_scale = {400.0, 400.0, 1.0};
        ground.world.m_rotation = glm::angleAxis(-0.5 * 3.14159265358979, glm::dvec3(1.0, 0.0, 0.0));
        ground.isMovable = false;
        const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(24));
        for (int row = -50; row < 50; ++row)
        {
            for (int column = -50; column < 50; ++column)
            {
                renderer::MeshProxy& mesh = f.AddInstance(sphere, material, {1.5 * column + 0.75, 0.4, 1.5 * row});
                mesh.world.m_scale = glm::dvec3(0.4);
                mesh.isMovable = false;
            }
        }
        const std::size_t ball = f.scene.meshes.size();
        f.AddInstance(sphere, material, {0.0, 1.4, -3.0}).world.m_scale = glm::dvec3(0.3);
        const auto addLight = [&](const glm::dvec3& position, float range) -> renderer::PunctualLightProxy& {
            renderer::PunctualLightProxy& light = f.scene.punctualLights.emplace_back();
            light.position = position;
            light.range = range;
            light.sourceRadius = 0.03f;
            light.intensity = 0.1f;
            light.isMovable = false;
            light.objectId = f.scene.punctualLights.size();
            return light;
        };

        const ScopedCVar timings("r.RDG.GpuTimings", true);
        rendercore::RdgGpuTimer timer(device);
        rendercore::RdgExecutor executor(device, f.pool, &timer);
        f.usedExecutor = &executor;
        const auto run = [&](const std::string& name, const std::function<void(int)>& move) {
            constexpr int kWarmUp = 24;
            constexpr int kMeasured = 30;
            std::map<std::string, double> sums;
            double milliseconds = 0.0;
            std::uint32_t staticFaces = 0;
            std::uint32_t movableFaces = 0;
            for (int i = 0; i < kWarmUp + kMeasured; ++i)
            {
                move(i);
                f.RenderBytes(SceneDebugView::None);
                if (i < kWarmUp)
                {
                    continue;
                }
                milliseconds += f.cpuMilliseconds / kMeasured;
                staticFaces += f.sceneRenderer->GetStats().staticShadowFaces;
                movableFaces += f.sceneRenderer->GetStats().movableShadowFaces;
                for (const rendercore::RdgGroupTiming& group : timer.GetTimings())
                {
                    sums[group.name] += static_cast<double>(group.milliseconds) / kMeasured;
                    sums["total"] += static_cast<double>(group.milliseconds) / kMeasured;
                }
            }
            std::string text;
            for (const char* group :
                 {"Lighting", "ShadowDepth", "LocalShadowCopy", "ShadowCeiling", "InstanceCulling", "ClusterCulling", "total"})
            {
                text += std::string(group) + " " + std::to_string(sums[group]) + ", ";
            }
            const renderer::SceneRendererStats& stats = f.sceneRenderer->GetStats();
            MESSAGE(name << ": " << text << "CPU " << milliseconds << " ms; " << stats.shadowedLights << " shadows, atlas "
                         << stats.usedShadowAtlasPercent << " %, " << staticFaces << " and " << movableFaces << " faces in "
                         << kMeasured << " frames");
            return staticFaces + movableFaces;
        };
        const auto still = [](int) {};
        run("Without lights", still);

        // Eight lights in the image, of which up to four reach most of the pixels.
        for (int i = 0; i < 8; ++i)
        {
            addLight({-5.25 + 3.5 * (i % 4), 2.2, -1.0 - 4.0 * (i / 4)}, 6.0f);
        }
        const auto moveBall = [&](int i) { f.scene.meshes[ball].world.m_position.x = 1.5 * std::sin(0.1 * i); };
        {
            const ScopedCVar noShadows("r.Shadows.Local.Enabled", false);
            run("8 lights without shadows", still);
            run("8 lights without shadows, a ball moves", moveBall);
        }
        for (const auto& [filter, name] : {std::pair(0, "hard"), std::pair(1, "PCF"), std::pair(2, "PCSS")})
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", filter);
            CHECK(run(std::string("8 lights, ") + name, still) == 0);
        }
        {
            const ScopedCVar farLayer("r.Shadows.PCSS.FarLayer", false);
            run("8 lights, PCSS without the wide tiles", still);
        }
        run("8 lights, a ball moves among them", moveBall);
        run("8 lights, one of them moves", [&](int i) { f.scene.punctualLights[1].position.x = -1.75 + 0.5 * std::sin(0.1 * i); });
        renderer::PunctualLightProxy& flashlight = addLight({0.25, 2.8, 8.9}, 20.0f);
        flashlight.type = renderer::PunctualLightType::Spot;
        flashlight.direction = {0.0f, -0.2425f, -0.9701f};
        flashlight.outerAngle = 0.35f;
        run("8 lights and a flashlight that moves",
            [&](int i) { f.scene.punctualLights[8].position.x = 0.25 + 0.2 * std::sin(0.1 * i); });
        f.scene.punctualLights.clear();
        for (int i = 0; i < 64; ++i)
        {
            addLight({-12.25 + 3.5 * (i % 8), 2.2, 2.0 - 3.5 * (i / 8)}, 4.0f);
        }
        CHECK(run("64 lights", still) == 0);
        run("64 lights, the camera walks", [&](int i) { f.scene.camera->position.z = 9.0 - 0.08 * i; });
        run("64 lights, 6 of them move", [&](int i) {
            for (std::size_t light = 18; light < 24; ++light)
            {
                f.scene.punctualLights[light].position.y = 2.2 + 0.2 * std::sin(0.1 * i);
            }
        });
        {
            const ScopedCVar noShadows("r.Shadows.Local.Enabled", false);
            run("64 lights without shadows", still);
        }
    }
    CHECK(device.WaitIdle());
}
