#pragma once

#include "Benchmark/BenchmarkFrame.h"

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <optional>

namespace reality::sandbox
{

// What the Game Thread copies for the Render Thread in every frame, through a rendercore::ProxyBuffer.
struct SandboxProxy
{
    rhi::Extent2D framebufferSize; // Pixels, for the swapchain.
    // Of the image that is rendered. If it is not the one of the swapchain, the window shows a part of it.
    rhi::Extent2D renderSize;
    std::optional<BenchmarkFrame> benchmark; // While BenchmarkRun measures.
    // Filled by engine::SceneExtractor in every frame.
    renderer::SceneProxy scene;
    // Filled by engine::ImGuiSession in every frame, and empty without it.
    renderer::ImGuiProxy imgui;
};

} // namespace reality::sandbox
