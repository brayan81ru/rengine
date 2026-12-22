#pragma once

#include "../../RealityRHI/Gpu/ScopedCVar.h"
#include "SceneFixture.h"

#include <RealityRenderer/Renderer/SceneDebugView.h>
#include <RealityRenderer/Renderer/SceneRenderer.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

// The frames of a SceneRenderer, read back.
struct RendererFixture : SceneFixture
{
    explicit RendererFixture(reality::rhi::Device& usedDevice, nvrhi::Format format = nvrhi::Format::SRGBA8_UNORM,
                             std::uint32_t outputSize = 64, std::uint32_t imageSize = 64)
        : SceneFixture(usedDevice, imageSize)
        , target(CreateTarget({outputSize, outputSize}, format))
        , sceneRenderer(reality::renderer::SceneRenderer::Create(usedDevice, pipelines, *tables, samplers, format))
    {
        REQUIRE(target);
        REQUIRE(sceneRenderer);
    }

    // In the format of the target.
    std::vector<std::byte> RenderBytes(reality::renderer::SceneDebugView view)
    {
        const ScopedCVar debugView("r.Debug.View", static_cast<std::int32_t>(view));
        std::vector<std::vector<std::byte>> readbacks;
        RunFrame([&] { CHECK(sceneRenderer->ApplyAssets(scene.assets)); },
                 [&](reality::rendercore::RenderGraph& frame) {
                     const auto output = frame.ImportTexture("Output", *target);
                     CHECK(sceneRenderer->AddPasses(frame, scene, output));
                     sceneRenderer->AddUiPass(frame, scene.ui, output);
                 },
                 std::span(std::addressof(target), 1), readbacks);
        scene.assets.Clear();
        return std::move(readbacks[0]);
    }

    // For formats of 4 bytes per pixel.
    Image Render(reality::renderer::SceneDebugView view)
    {
        return {target->getDesc().width, target->getDesc().height, RenderBytes(view)};
    }

    nvrhi::TextureHandle target;
    std::unique_ptr<reality::renderer::SceneRenderer> sceneRenderer;
};
