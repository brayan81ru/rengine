// The shadow of the Sun traced with rays, through the view of its visibility: the same as that of the cascades, still
// while nothing moves, and without a trail when something does.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "../../RealityRenderCore/Gpu/WorkerBlocker.h"
#include "RendererFixture.h"

#include <RealityRHI/RayTracing/RayTracingSupport.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <cstdlib>
#include <memory>

using namespace reality;
using renderer::SceneDebugView;

namespace
{

// A white floor seen from above and, over it, a square that casts its shadow on it.
struct ShadowScene : RendererFixture
{
    explicit ShadowScene(rhi::Device& usedDevice, float angularRadius, core::ThreadPool* pipelineWorkers = nullptr)
        : RendererFixture(usedDevice, nvrhi::Format::RGBA8_UNORM, 256, 256, nullptr, pipelineWorkers)
    {
        const core::AssetId material = AddMaterial("White", MaterialBuilder());
        const core::AssetId quad = AddMesh("Quad", MeshSource::Quad());
        const glm::dquat flat = glm::angleAxis(-glm::half_pi<double>(), glm::dvec3(1.0, 0.0, 0.0));
        renderer::MeshProxy& floor = AddInstance(quad, material, {0.0, -2.0, -4.0});
        floor.world.m_rotation = flat;
        floor.world.m_scale = glm::dvec3(8.0);
        renderer::MeshProxy& square = AddInstance(quad, material, {0.0, -1.0, -4.0});
        square.world.m_rotation = flat;
        square.world.m_scale = glm::dvec3(1.5);
        caster = scene.meshes.size() - 1;
        renderer::DirectionalLightProxy sun;
        sun.direction = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.2f));
        sun.illuminance = 100000.0f;
        sun.angularRadius = angularRadius;
        scene.directionalLights.push_back(sun);
    }

    Image Settle(int count = 40)
    {
        for (int i = 1; i < count; ++i)
        {
            Render(SceneDebugView::ShadowVisibility);
        }
        return Render(SceneDebugView::ShadowVisibility);
    }

    static std::uint32_t CountApart(const Image& a, const Image& b, int tolerance)
    {
        std::uint32_t count = 0;
        for (std::uint32_t y = 0; y < a.height; ++y)
        {
            for (std::uint32_t x = 0; x < a.width; ++x)
            {
                count += std::abs(int(a.At(x, y)[0]) - int(b.At(x, y)[0])) > tolerance ? 1u : 0u;
            }
        }
        return count;
    }

    std::size_t caster = 0;
};

template <class Test>
void RunWithRays(Test&& test)
{
    const ScopedCVar enabled("r.RayTracing.Enabled", true);
    RunValidated([&](rhi::Device& device) {
        if (!rhi::RayTracingSupport::IsEnabled(device.GetCaps()))
        {
            MESSAGE("SKIPPED: no ray tracing on this device");
            return;
        }
        test(device);
    });
}

} // namespace

TEST_CASE("Ray traced shadows: where the cascades are sure, they say the same")
{
    RunWithRays([](rhi::Device& device) {
        ShadowScene f(device, 0.0047f);
        const Image traced = f.Settle();
        CHECK(f.sceneRenderer->GetStats().isSunShadowRayTraced);
        const ScopedCVar rayTraced("r.Shadows.RayTraced", false);
        const Image cascades = f.Settle(3);
        CHECK_FALSE(f.sceneRenderer->GetStats().isSunShadowRayTraced);
        const std::uint32_t apart = ShadowScene::CountApart(traced, cascades, 64);
        MESSAGE(apart, " pixels apart from the cascades");
        CHECK(apart < 256 * 256 / 100); // Only the edges.
    });
}

TEST_CASE("Ray traced shadows: the cascades until their pipelines are ready, and then they enter without a flicker")
{
    RunWithRays([](rhi::Device& device) {
        core::ThreadPool workers(1);
        auto rayTraced = std::make_unique<ScopedCVar>("r.Shadows.RayTraced", false); // So the start does not ask for them.
        ShadowScene f(device, 0.0047f, &workers);
        f.Settle(2);
        f.pipelines.WaitAll(); // That of the view.
        const Image cascades = f.Settle(3);

        WorkerBlocker blocker(workers);
        rayTraced = nullptr;
        for (int frame = 0; frame < 3; ++frame)
        {
            CHECK(ShadowScene::CountApart(f.Render(SceneDebugView::ShadowVisibility), cascades, 0) == 0);
            CHECK_FALSE(f.sceneRenderer->GetStats().isSunShadowRayTraced);
        }
        CHECK(f.pipelines.GetStats().pendingCount != 0);
        blocker.Release();
        f.pipelines.WaitAll();
        Image previous = cascades;
        for (int frame = 0; frame < 30; ++frame)
        {
            const Image next = f.Render(SceneDebugView::ShadowVisibility);
            CHECK(f.sceneRenderer->GetStats().isSunShadowRayTraced);
            // Only the edges, as in the comparison of both, and never a frame that is not one nor the other.
            CAPTURE(frame);
            const std::uint32_t apart = ShadowScene::CountApart(previous, next, 64);
            if (frame < 3)
            {
                MESSAGE("frame ", frame, ": ", apart, " pixels change");
            }
            CHECK(apart < (frame == 0 ? 256 * 256 / 100 : 32));
            previous = next;
        }
    });
}

TEST_CASE("Ray traced shadows: a still image does not flicker, also with a wide penumbra")
{
    RunWithRays([](rhi::Device& device) {
        ShadowScene f(device, 0.05f);
        Image previous = f.Settle(80);
        for (int frame = 0; frame < 4; ++frame)
        {
            const Image next = f.Render(SceneDebugView::ShadowVisibility);
            const std::uint32_t moving = ShadowScene::CountApart(previous, next, 8);
            MESSAGE(moving, " pixels change by more than 8 of 255; more than 3: ",
                    ShadowScene::CountApart(previous, next, 3));
            CHECK(moving < 32);
            previous = next;
        }
    });
}

TEST_CASE("Ray traced shadows: what stops casting leaves no trail")
{
    RunWithRays([](rhi::Device& device) {
        ShadowScene f(device, 0.0047f);
        f.Settle();
        f.scene.meshes[f.caster].world.m_position.x += 100.0;
        const Image after = f.Settle(3);
        const ScopedCVar rayTraced("r.Shadows.RayTraced", false);
        const Image expected = f.Settle(3);
        const std::uint32_t apart = ShadowScene::CountApart(after, expected, 24);
        MESSAGE(apart, " pixels still in shadow");
        CHECK(apart < 64);
    });
}

TEST_CASE("Ray traced shadows: a wide penumbra follows the caster that moves")
{
    RunWithRays([](rhi::Device& device) {
        ShadowScene f(device, 0.05f);
        f.Settle();
        for (int frame = 0; frame < 30; ++frame)
        {
            f.scene.meshes[f.caster].world.m_position.x += 0.02;
            f.Render(SceneDebugView::ShadowVisibility);
        }
        const Image moving = f.Render(SceneDebugView::ShadowVisibility);
        const Image settled = f.Settle(80);
        // The penumbra is a few pixels wide and the caster moves almost one for each frame, so a delay of only one of them
        // is already about 64. Without the limit to what is kept, 634 pixels are apart.
        const std::uint32_t apart = ShadowScene::CountApart(moving, settled, 80);
        MESSAGE(apart, " pixels behind the caster by more than 80 of 255; more than 48: ",
                ShadowScene::CountApart(moving, settled, 48));
        CHECK(apart < 64);
    });
}

TEST_CASE("Ray traced shadows: what does not cast shadows is not in the rays")
{
    RunWithRays([](rhi::Device& device) {
        ShadowScene f(device, 0.0047f);
        const Image with = f.Settle(4);
        f.scene.meshes[f.caster].isCastingShadows = false;
        const Image without = f.Settle(4);
        CHECK(ShadowScene::CountApart(with, without, 128) > 500);
        const ScopedCVar shadows("r.Shadows.Enabled", false);
        const Image unshadowed = f.Settle(4);
        CHECK_FALSE(f.sceneRenderer->GetStats().isSunShadowRayTraced);
        CHECK(ShadowScene::CountApart(without, unshadowed, 8) == 0);
    });
}
