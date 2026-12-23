// Limits of Vulkan that this GPU may exceed by far and others, such as those of MoltenVK, do not. The validation layers
// only know those of the device.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/DeviceFeature.h>
#include <RealityRenderCore/Shaders/ComputePipelineId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/MeshletPipelineId.h>
#include <RealityRenderCore/Shaders/MeshletPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibraryStats.h>
#include <RealityRenderer/ImGui/ImGuiRenderer.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>

using namespace reality;

namespace
{

// The least that Vulkan guarantees for maxPerStageDescriptorSamplers.
constexpr std::uint32_t kMaxSamplersPerStage = 16;

std::uint32_t CountSamplers(const nvrhi::BindingLayoutVector& layouts, nvrhi::ShaderType stage)
{
    std::uint32_t count = 0;
    for (const nvrhi::BindingLayoutHandle& layout : layouts)
    {
        if (const nvrhi::BindingLayoutDesc* const desc = layout->getDesc())
        {
            for (const nvrhi::BindingLayoutItem& item : desc->bindings)
            {
                const bool isCounted =
                    item.type == nvrhi::ResourceType::Sampler && (desc->visibility & stage) != nvrhi::ShaderType::None;
                count += isCounted ? item.getArraySize() : 0u;
            }
        }
        else if (const nvrhi::BindlessLayoutDesc* const bindless = layout->getBindlessDesc())
        {
            for (const nvrhi::BindingLayoutItem& item : bindless->registerSpaces)
            {
                const bool isCounted = item.type == nvrhi::ResourceType::Sampler
                    && (bindless->visibility & stage) != nvrhi::ShaderType::None;
                count += isCounted ? bindless->maxCapacity : 0u;
            }
        }
    }
    return count;
}

} // namespace

TEST_CASE("Pipeline limits: no pipeline of the renderer has more than 16 samplers in a stage")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        // A frame with everything, in case a pass creates its pipelines when it is used.
        f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), core::AssetId{}, {0.0, 0.0, -1.0}).isSelected = true;
        f.scene.environment.emplace().intensity = 1.0f;
        f.scene.debugDraw.m_lines.emplace_back().m_end = {0.0, 0.0, -1.0};
        f.scene.debugDraw.m_triangles.emplace_back();
        f.scene.ui.quads.emplace_back().rect.size = {8.0f, 8.0f};
        f.Render(renderer::SceneDebugView::None);
        const auto imgui = renderer::ImGuiRenderer::Create(device, f.pipelines, *f.tables, f.samplers,
                                                           f.target->getDesc().format);
        REQUIRE(imgui);

        // Ids are consecutive, so that of one more graphics pipeline is how many there were.
        rendercore::GraphicsPipelineRequest last;
        last.vertexShader = {"Outline/JumpFlood", "mainVS", nvrhi::ShaderType::Vertex, {}};
        last.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::NotEqual;
        last.framebufferInfo.setDepthFormat(nvrhi::Format::D32);
        const std::uint32_t graphicsCount = ToIndex(f.pipelines.RequestNow(last));
        // The same for those with a mesh shader: one of the renderer, with another state.
        std::uint32_t meshletCount = 0;
        const auto getMeshlet = [&f](std::uint32_t i) {
            return f.pipelines.Get(static_cast<rendercore::MeshletPipelineId>(i));
        };
        if (device.GetCaps().Has(rhi::DeviceFeature::MeshShader))
        {
            const nvrhi::MeshletPipelineDesc& first = getMeshlet(0)->getDesc();
            rendercore::MeshletPipelineRequest lastMeshlet;
            lastMeshlet.meshShader = {"GBuffer/Mesh", "clusterMS", nvrhi::ShaderType::Mesh, {}};
            lastMeshlet.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::NotEqual;
            lastMeshlet.bindingLayouts = first.bindingLayouts;
            lastMeshlet.framebufferInfo.setDepthFormat(nvrhi::Format::D32);
            meshletCount = ToIndex(f.pipelines.RequestNow(lastMeshlet));
            CHECK(meshletCount >= 24);
        }
        const rendercore::PipelineLibraryStats stats = f.pipelines.GetStats();
        REQUIRE(stats.failedCount == 0);
        REQUIRE(stats.pendingCount == 0);
        const std::uint32_t computeCount =
            stats.readyCount - graphicsCount - 1 - (meshletCount != 0 ? meshletCount + 1 : 0);
        CHECK(graphicsCount >= 34);
        CHECK(computeCount >= 5);

        std::uint32_t largest = 0;
        const auto check = [&](const nvrhi::BindingLayoutVector& layouts, nvrhi::ShaderType stage) {
            const std::uint32_t count = CountSamplers(layouts, stage);
            largest = std::max(largest, count);
            CHECK(count <= kMaxSamplersPerStage);
        };
        for (std::uint32_t i = 0; i < graphicsCount; ++i)
        {
            const nvrhi::IGraphicsPipeline* const pipeline =
                f.pipelines.Get(static_cast<rendercore::GraphicsPipelineId>(i));
            REQUIRE(pipeline != nullptr);
            const nvrhi::GraphicsPipelineDesc& desc = pipeline->getDesc();
            CAPTURE(i);
            const std::string name = desc.PS ? desc.PS->getDesc().debugName : desc.VS->getDesc().debugName;
            CAPTURE(name);
            check(desc.bindingLayouts, nvrhi::ShaderType::Vertex);
            check(desc.bindingLayouts, nvrhi::ShaderType::Pixel);
        }
        for (std::uint32_t i = 0; i < computeCount; ++i)
        {
            const nvrhi::IComputePipeline* const pipeline =
                f.pipelines.Get(static_cast<rendercore::ComputePipelineId>(i));
            REQUIRE(pipeline != nullptr);
            CAPTURE(i);
            const std::string name = pipeline->getDesc().CS->getDesc().debugName;
            CAPTURE(name);
            check(pipeline->getDesc().bindingLayouts, nvrhi::ShaderType::Compute);
        }
        for (std::uint32_t i = 0; i < meshletCount; ++i)
        {
            const nvrhi::IMeshletPipeline* const pipeline = getMeshlet(i);
            REQUIRE(pipeline != nullptr);
            CAPTURE(i);
            check(pipeline->getDesc().bindingLayouts, nvrhi::ShaderType::Mesh);
            check(pipeline->getDesc().bindingLayouts, nvrhi::ShaderType::Pixel);
        }
        CHECK(largest > 1); // Those of the materials: they have been counted.
    });
}
