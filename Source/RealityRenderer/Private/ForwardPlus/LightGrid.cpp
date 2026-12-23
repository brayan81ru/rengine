#include "ForwardPlus/LightGrid.h"

#include "ForwardPlus/LightGridLayout.h"
#include "ForwardPlus/LightGridSettings.h"
#include "ForwardPlus/PunctualLightDistance.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/LightGridBuildConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderer/Scene/RelativeCamera.h>
#include <RealityRenderer/Scene/SceneProxy.h>
#include <ShaderLayouts/ForwardPlus/BuildLightGrid.h>

#include <nvrhi/utils.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::renderer
{
namespace
{

namespace layout = shaderlayout::ForwardPlus::BuildLightGrid;
static_assert(layout::LightGridConstants::Matches<LightGridConstants>());
static_assert(layout::LightGridBuildConstants::Matches<LightGridBuildConstants>());
static_assert(layout::PunctualLightData::Matches<PunctualLightData>());

// The bindings of Shaders/ForwardPlus/BuildLightGrid.hlsl.
constexpr std::uint32_t kConstantsSlot = 0;
constexpr std::uint32_t kLightsSlot = 1;
constexpr std::uint32_t kCellsSlot = 2;
constexpr std::uint32_t kPushConstantsSlot = 3;

constexpr std::uint32_t kGroupSize = 4; // GROUP_SIZE of the shader.

// The largest structured buffer that every device can bind: maxStorageBufferRange of Vulkan is at least 2^27 bytes.
constexpr std::uint32_t kMaxWords = (1u << 27) / sizeof(std::uint32_t);

constexpr std::uint32_t GetGroupCount(std::uint32_t size) noexcept
{
    return (size + kGroupSize - 1) / kGroupSize;
}

} // namespace

LightGrid::LightGrid(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<LightGrid> LightGrid::Create(const RendererContext& context)
{
    std::unique_ptr<LightGrid> grid(new LightGrid(context));
    // With room for all of them, so it never grows.
    grid->m_lightBuffer =
        DynamicBuffer::Create(context, "Punctual lights", sizeof(PunctualLightData), PunctualLightList::kMaxLights);
    grid->m_constantsBuffer = GpuFactory::CreateBuffer(
        context.device,
        nvrhi::utils::CreateVolatileConstantBufferDesc(static_cast<std::uint32_t>(sizeof(LightGridConstants)),
                                                       "Light grid", rhi::FramesInFlight::kMaxCount + 1));
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Compute;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kConstantsSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kLightsSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(kCellsSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(LightGridBuildConstants)));
    grid->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!grid->m_lightBuffer || !grid->m_constantsBuffer || !grid->m_layout)
    {
        REALITY_LOG(LogRenderer, Error, "The resources of the grid of lights could not be created");
        return nullptr;
    }

    rendercore::ComputePipelineRequest request;
    request.shader = {"ForwardPlus/BuildLightGrid", "MainCS", nvrhi::ShaderType::Compute, {}};
    request.bindingLayouts.push_back(grid->m_layout);
    grid->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(grid->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the grid of lights could not be created");
        return nullptr;
    }
    return grid;
}

LightGridView LightGrid::AddPasses(rendercore::RenderGraph& graph, const SceneProxy& scene,
                                   const RelativeCamera& camera, float nearPlane, rhi::Extent2D extent,
                                   const LightGridSettings& settings, std::span<const std::uint32_t> shadowOfLight)
{
    std::span<const PunctualLightData> lights;
    if (settings.isEnabled)
    {
        m_lights.Build(scene, camera, PunctualLightDistance::FromCVars(), shadowOfLight);
        lights = m_lights.GetLights();
    }

    LightGridSettings used = settings;
    used.maxDistance = std::max(settings.maxDistance, nearPlane * 2.0f);
    const auto lightCount = static_cast<std::uint32_t>(lights.size());
    m_constants = LightGridLayout::MakeConstants(camera, nearPlane, extent, used, lightCount);
    while (LightGridLayout::GetWordCount(m_constants) > kMaxWords)
    {
        // Small tiles with a huge image: larger ones give the same light, only slower.
        used.tileSize *= 2;
        m_constants = LightGridLayout::MakeConstants(camera, nearPlane, extent, used, lightCount);
    }

    LightGridView view;
    if (lights.empty())
    {
        // The shaders need a buffer, although nobody reads it.
        rendercore::RdgBufferDesc none;
        none.structStride = sizeof(PunctualLightData);
        none.byteSize = none.structStride;
        view.lights = graph.CreateBuffer("No lights", none);
    }
    else
    {
        view.lights = m_lightBuffer->AddUploadPass(graph, std::as_bytes(lights));
        if (view.lights == rendercore::RdgBufferId::Invalid)
        {
            return {};
        }
    }
    rendercore::RdgBufferDesc cells;
    cells.structStride = sizeof(std::uint32_t);
    // Rounded up, so that lights that come and go do not ask for other buffers in each frame.
    cells.byteSize = std::uint64_t{std::bit_ceil(LightGridLayout::GetWordCount(m_constants))} * cells.structStride;
    view.cells = graph.CreateBuffer("Light cells", cells);
    view.constants = m_constantsBuffer;

    rendercore::RdgPassBuilder pass = graph.AddPass("LightGrid", rendercore::RdgPassKind::Compute);
    if (lights.empty())
    {
        pass.Write(view.lights, rendercore::RdgAccess::Uav, rendercore::RdgLoad::Discard); // Declared, not written.
    }
    else
    {
        pass.Read(view.lights, rendercore::RdgAccess::NonPixelShaderRead);
    }
    pass.Write(view.cells, rendercore::RdgAccess::Uav, rendercore::RdgLoad::Discard);
    pass.Execute([this, view, extent](const rendercore::RdgPassContext& context) {
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.writeBuffer(m_constantsBuffer, &m_constants, sizeof(m_constants));
        if (m_constants.lightCount == 0)
        {
            return; // Nobody reads the cells.
        }
        nvrhi::BindingSetDesc desc;
        desc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kConstantsSlot, m_constantsBuffer))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kLightsSlot, &context.GetBuffer(view.lights)))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(kCellsSlot, &context.GetBuffer(view.cells)))
            .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(LightGridBuildConstants)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layout);
        // Create left it ready, and PipelineLibrary never takes one back.
        nvrhi::IComputePipeline* const pipeline = m_context.pipelines.Get(m_pipeline);
        REALITY_ASSERT(pipeline != nullptr);
        if (set == nullptr || pipeline == nullptr)
        {
            // The cells have anything: shade without these lights.
            m_constants.lightCount = 0;
            m_constants.wordsPerCell = 0;
            commands.writeBuffer(m_constantsBuffer, &m_constants, sizeof(m_constants));
            return;
        }
        nvrhi::ComputeState state;
        state.pipeline = pipeline;
        state.bindings.push_back(set);
        commands.setComputeState(state);
        const LightGridBuildConstants constants{
            1.0f / glm::vec2(static_cast<float>(extent.width), static_cast<float>(extent.height))};
        commands.setPushConstants(&constants, sizeof(constants));
        commands.dispatch(GetGroupCount(m_constants.gridSize.x), GetGroupCount(m_constants.gridSize.y),
                          GetGroupCount(m_constants.gridSize.z));
    });
    return view;
}

} // namespace reality::renderer
