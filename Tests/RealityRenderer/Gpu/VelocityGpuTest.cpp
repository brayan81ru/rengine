// The velocity of the G-buffer, read through its view of r.Debug.View: grey is no motion.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include <doctest/doctest.h>

#include <cstdlib>

using namespace reality;
using renderer::SceneDebugView;

TEST_CASE("Velocity: only what has moved, and only while it moves")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device, nvrhi::Format::RGBA8_UNORM, 64, 64);
        const core::AssetId material = f.AddMaterial("Plain", MaterialBuilder());
        auto& quad = f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), material, {0.0, 0.0, -4.0});
        const auto red = [&] {
            const Image image = f.Render(SceneDebugView::Velocity);
            return static_cast<int>(image.At(32, 32)[0]);
        };
        f.Render(SceneDebugView::Velocity);
        CHECK(std::abs(red() - 128) <= 1);

        // With a field of view of 90 degrees, 4 m away, 0.25 m are 2 pixels of 64. It was to the left: 8 codes less than
        // grey for each pixel.
        quad.world.m_position.x += 0.25;
        CHECK(std::abs(red() - 112) <= 3);
        CHECK(std::abs(red() - 128) <= 1); // It has stopped.

        // The camera also makes everything move.
        f.scene.camera->position.x += 0.25;
        CHECK(std::abs(red() - 144) <= 3);
        CHECK(std::abs(red() - 128) <= 1);
    });
}
