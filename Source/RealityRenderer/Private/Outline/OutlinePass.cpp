#include "Outline/OutlinePass.h"

#include "Deferred/GBuffer.h"
#include "Deferred/IndirectMeshPass.h"
#include "Deferred/SceneDrawLists.h"
#include "GpuScene/SceneBufferIds.h"
#include "Material/MaterialProgram.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/JumpFloodConstants.h"
#include "ShaderTypes/OutlineConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Outline/JumpFlood.h>
#include <ShaderLayouts/Outline/Outline.h>

#include <cstddef>
#include <cstdint>
#include <utility>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Outline::JumpFlood::JumpFloodConstants::Matches<JumpFloodConstants>());
static_assert(shaderlayout::Outline::Outline::OutlineConstants::Matches<OutlineConstants>());

// The bindings of Shaders/Outline/JumpFlood.hlsl.
constexpr std::uint32_t kJumpFloodSeedsSlot = 0;
constexpr std::uint32_t kJumpFloodPushConstantsSlot = 1;

// The bindings of Shaders/Outline/Outline.hlsl.
constexpr std::uint32_t kSeedsSlot = 0;
constexpr std::uint32_t kSceneDepthSlot = 1;
constexpr std::uint32_t kSelectionDepthSlot = 2;
constexpr std::uint32_t kPushConstantsSlot = 3;
constexpr std::uint32_t kIdentitySlot = 4;

constexpr std::uint8_t kSelectedStencil = 1;

rendercore::GraphicsPipelineRequest MakeFullscreenRequest(const char* shader, const char* pixelEntry)
{
    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {shader, "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{shader, pixelEntry, nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    return request;
}

// A triangle that covers the framebuffer. set: null if the shader has no bindings. constants: null if it has none.
void DrawFullscreen(const rendercore::RdgPassContext& context, nvrhi::IGraphicsPipeline* pipeline,
                    nvrhi::IBindingSet* set, const void* constants, std::size_t constantsSize)
{
    if (pipeline == nullptr)
    {
        return;
    }
    nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
    nvrhi::GraphicsState state;
    state.pipeline = pipeline;
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
    if (set != nullptr)
    {
        state.bindings.push_back(set);
    }
    nvrhi::ICommandList& commands = context.GetCommandList();
    commands.setGraphicsState(state);
    if (constants != nullptr)
    {
        commands.setPushConstants(constants, constantsSize);
    }
    commands.draw(nvrhi::DrawArguments().setVertexCount(3));
}

} // namespace

OutlinePass::OutlinePass(const RendererContext& context, const SceneBindings& bindings,
                         nvrhi::Format outputFormat) noexcept
    : m_context(context)
    , m_bindings(bindings)
    , m_outputFormat(outputFormat)
{
}

bool OutlinePass::IsSupported(const rhi::Device& device)
{
    using nvrhi::FormatSupport;
    bool isSupported = true;
    for (const nvrhi::Format format : {kSelectionFormat, kSeedFormat, kIdentityFormat})
    {
        const FormatSupport needed = FormatSupport::Texture | FormatSupport::ShaderLoad
            | (format == kSelectionFormat ? FormatSupport::DepthStencil : FormatSupport::RenderTarget);
        if ((device.GetNvrhi().queryFormatSupport(format) & needed) != needed)
        {
            REALITY_LOG(LogRenderer, Warning, "The device cannot draw to and sample {}: there is no selection outline",
                        nvrhi::getFormatInfo(format).name);
            isSupported = false;
        }
    }
    return isSupported;
}

std::unique_ptr<OutlinePass> OutlinePass::Create(const RendererContext& context, const SceneBindings& bindings,
                                                 nvrhi::Format outputFormat)
{
    std::unique_ptr<OutlinePass> pass(new OutlinePass(context, bindings, outputFormat));

    nvrhi::BindingLayoutDesc jumpFloodLayout;
    jumpFloodLayout.visibility = nvrhi::ShaderType::Pixel;
    jumpFloodLayout.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kJumpFloodSeedsSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kJumpFloodPushConstantsSlot, sizeof(JumpFloodConstants)));
    pass->m_jumpFloodLayout = GpuFactory::CreateLayout(context.device, jumpFloodLayout);

    nvrhi::BindingLayoutDesc compositeLayout;
    compositeLayout.visibility = nvrhi::ShaderType::Pixel;
    compositeLayout.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kSeedsSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kSceneDepthSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kSelectionDepthSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(OutlineConstants)))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kIdentitySlot));
    pass->m_compositeLayout = GpuFactory::CreateLayout(context.device, compositeLayout);
    pass->m_selectionPipelines.instanceLayout = IndirectMeshPass::CreateLayout(context, false);
    pass->m_selectionPipelines.clusterLayout = IndirectMeshPass::CreateLayout(context, true);
    pass->m_identityPipelines.instanceLayout = pass->m_selectionPipelines.instanceLayout;
    pass->m_identityPipelines.clusterLayout = pass->m_selectionPipelines.clusterLayout;
    if (!pass->m_jumpFloodLayout || !pass->m_compositeLayout || !pass->m_selectionPipelines.instanceLayout ||
        !pass->m_selectionPipelines.clusterLayout)
    {
        return nullptr;
    }

    bool isReady = true;
    const auto create = [&](const rendercore::GraphicsPipelineRequest& request) {
        const rendercore::GraphicsPipelineId id = context.pipelines.RequestNow(request);
        isReady = isReady && context.pipelines.GetStatus(id) == rendercore::PipelineStatus::Ready;
        return id;
    };

    rendercore::GraphicsPipelineRequest seed = MakeFullscreenRequest("Outline/JumpFlood", "seedPS");
    nvrhi::DepthStencilState& seedState = seed.renderState.depthStencilState;
    seedState.stencilEnable = true;
    seedState.stencilWriteMask = 0;
    seedState.stencilRefValue = kSelectedStencil;
    seedState.frontFaceStencil.stencilFunc = nvrhi::ComparisonFunc::Equal;
    seedState.backFaceStencil.stencilFunc = nvrhi::ComparisonFunc::Equal;
    seed.framebufferInfo.addColorFormat(kSeedFormat).setDepthFormat(kSelectionFormat);
    pass->m_seedPipeline = create(seed);

    rendercore::GraphicsPipelineRequest jumpFlood = MakeFullscreenRequest("Outline/JumpFlood", "mainPS");
    jumpFlood.bindingLayouts.push_back(pass->m_jumpFloodLayout);
    jumpFlood.framebufferInfo.addColorFormat(kSeedFormat);
    pass->m_jumpFloodPipeline = create(jumpFlood);

    rendercore::GraphicsPipelineRequest composite = MakeFullscreenRequest("Outline/Outline", "mainPS");
    composite.renderState.blendState.targets[0]
        .setBlendEnable(true)
        .setSrcBlend(nvrhi::BlendFactor::SrcAlpha)
        .setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
        .setSrcBlendAlpha(nvrhi::BlendFactor::One)
        .setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
    composite.bindingLayouts.push_back(pass->m_compositeLayout);
    composite.framebufferInfo.addColorFormat(outputFormat);
    pass->m_compositePipeline = create(composite);
    if (!isReady)
    {
        REALITY_LOG(LogRenderer, Error, "The pipelines of the outline could not be created");
        return nullptr;
    }
    return pass;
}

void OutlinePass::AddProgram(MaterialProgramId id, const MaterialProgram& program, bool isBlocking)
{
    REALITY_ASSERT(static_cast<std::size_t>(id) == m_selectionPipelines.programs.size());
    MeshPipelineSet& pipelines = m_selectionPipelines.programs.emplace_back();
    MeshPipelineSet& identities = m_identityPipelines.programs.emplace_back();
    for (const bool isMasked : {false, true})
    {
        for (const bool isTwoSided : {false, true})
        {
            for (const bool isMirrored : {false, true})
            {
                MeshPipelineDesc description =
                    IndirectMeshPass::MakeDepthDesc({isMasked, isTwoSided, isMirrored}, program);
                nvrhi::DepthStencilState& state = description.renderState.depthStencilState;
                state.stencilEnable = true;
                state.stencilRefValue = kSelectedStencil;
                state.frontFaceStencil.passOp = nvrhi::StencilOp::Replace;
                state.backFaceStencil.passOp = nvrhi::StencilOp::Replace;
                description.framebufferInfo.setDepthFormat(kSelectionFormat);
                IndirectMeshPass::RequestPipelines(m_context, m_bindings, m_selectionPipelines, description, isBlocking,
                                                   pipelines);

                // The holes of masked materials are already in the depth: one pixel shader for all.
                description.pixelShader =
                    rendercore::ShaderKey{"Outline/Identity", "mainPS", nvrhi::ShaderType::Pixel, {}};
                state.depthFunc = nvrhi::ComparisonFunc::Equal;
                state.depthWriteEnable = false;
                state.stencilEnable = false;
                description.framebufferInfo.addColorFormat(kIdentityFormat);
                IndirectMeshPass::RequestPipelines(m_context, m_bindings, m_identityPipelines, description, isBlocking,
                                                   identities);
            }
        }
    }
}

rendercore::PipelineStatus OutlinePass::GetProgramStatus(MaterialProgramId id) const
{
    const rendercore::PipelineStatus status =
        IndirectMeshPass::GetStatus(m_context, m_selectionPipelines.programs[static_cast<std::size_t>(id)]);
    return status != rendercore::PipelineStatus::Ready
        ? status
        : IndirectMeshPass::GetStatus(m_context, m_identityPipelines.programs[static_cast<std::size_t>(id)]);
}

void OutlinePass::AddPasses(rendercore::RenderGraph& graph, const GBuffer& gbuffer,
                            const MaterialPrograms& programs, const GpuScene& scene,
                            const MeshTables& meshes, const SceneBufferIds& sceneBuffers, const SceneDrawLists& lists,
                            const OutlineSettings& settings, bool isSeparating,
                            rendercore::RdgTextureId output)
{
    using rendercore::RdgAccess;
    using rendercore::RdgLoad;
    using rendercore::RdgPassKind;
    const std::uint32_t jumpPassCount = settings.GetJumpPassCount();
    if ((!lists.HasInstances() && !lists.HasClusters()) || jumpPassCount == 0)
    {
        return;
    }

    // Copies: creating textures moves the resources of the graph.
    const rendercore::RdgTextureDesc image = graph.GetResources()[ToIndex(gbuffer.depth)].texture;
    const rendercore::RdgTextureDesc target = graph.GetResources()[ToIndex(output)].texture;
    rendercore::RdgTextureDesc desc;
    desc.width = image.width;
    desc.height = image.height;
    desc.format = kSelectionFormat;
    const rendercore::RdgTextureId selection = graph.CreateTexture("Outline.Selection", desc);
    desc.format = kIdentityFormat;
    const rendercore::RdgTextureId identity = graph.CreateTexture("Outline.Identity", desc);
    desc.format = kSeedFormat;
    rendercore::RdgTextureId source = graph.CreateTexture("Outline.SeedsA", desc);
    rendercore::RdgTextureId destination = graph.CreateTexture("Outline.SeedsB", desc);

    const auto addSelectionPass = [&](const char* name, const SceneDrawLists& part, RdgLoad load,
                                      rendercore::RdgPassFlags flags) {
        rendercore::RdgPassBuilder pass = graph.AddPass(name, RdgPassKind::Raster);
        pass.Flags(flags);
        IndirectMeshPass::DeclareReads(pass, sceneBuffers, part);
        pass.Depth({.texture = selection, .load = load, .clearDepth = 0.0f, .clearStencil = 0});
        pass.Execute([this, &programs, &scene, &meshes, part](const rendercore::RdgPassContext& context) {
            IndirectMeshPass::Draw(context, m_context, m_bindings, m_selectionPipelines, programs, scene, meshes, part);
        });
    };
    addSelectionPass("OutlineSelection", lists.GetInstances(), RdgLoad::Clear, rendercore::RdgPassFlags::None);
    if (lists.HasClusters())
    {
        addSelectionPass("OutlineSelection.Clusters", lists.GetClusters(), RdgLoad::Keep, lists.GetClusterPassFlags());
    }

    const auto addIdentityPass = [&](const char* name, const SceneDrawLists& part, RdgLoad load,
                                     rendercore::RdgPassFlags flags) {
        rendercore::RdgPassBuilder pass = graph.AddPass(name, RdgPassKind::Raster);
        pass.Flags(flags);
        IndirectMeshPass::DeclareReads(pass, sceneBuffers, part);
        pass.Color({.texture = identity, .load = load, .clearColor = nvrhi::Color(0.0f)});
        pass.Depth({.texture = selection, .load = RdgLoad::Keep, .isReadOnly = true});
        pass.Execute([this, &programs, &scene, &meshes, part](const rendercore::RdgPassContext& context) {
            IndirectMeshPass::Draw(context, m_context, m_bindings, m_identityPipelines, programs, scene, meshes, part);
        });
    };
    addIdentityPass("OutlineIdentity", lists.GetInstances(), RdgLoad::Clear, rendercore::RdgPassFlags::None);
    if (lists.HasClusters())
    {
        addIdentityPass("OutlineIdentity.Clusters", lists.GetClusters(), RdgLoad::Keep, lists.GetClusterPassFlags());
    }

    rendercore::RdgPassBuilder seedPass = graph.AddPass("OutlineSeeds", RdgPassKind::Raster);
    seedPass.Color(
        {.texture = source, .load = RdgLoad::Clear, .clearColor = nvrhi::Color(static_cast<float>(kNoSeed))});
    seedPass.Depth({.texture = selection, .load = RdgLoad::Keep, .isReadOnly = true});
    seedPass.Execute([this](const rendercore::RdgPassContext& context) {
        DrawFullscreen(context, m_context.pipelines.Get(m_seedPipeline), nullptr, nullptr, 0);
    });

    // The powers of two down to 1, and 1 again.
    for (std::uint32_t i = 0; i < jumpPassCount; ++i)
    {
        JumpFloodConstants constants;
        constants.step = i + 1 < jumpPassCount ? 1 << (jumpPassCount - 2 - i) : 1;
        rendercore::RdgPassBuilder jumpPass = graph.AddPass("OutlineJumpFlood", RdgPassKind::Raster);
        jumpPass.Read(source, RdgAccess::PixelShaderRead);
        jumpPass.Color({.texture = destination, .load = RdgLoad::Discard});
        jumpPass.Execute([this, source, constants](const rendercore::RdgPassContext& context) {
            nvrhi::BindingSetDesc bindings;
            bindings.addItem(nvrhi::BindingSetItem::Texture_SRV(kJumpFloodSeedsSlot, &context.GetTexture(source)))
                .addItem(nvrhi::BindingSetItem::PushConstants(kJumpFloodPushConstantsSlot, sizeof(constants)));
            nvrhi::IBindingSet* const set = m_context.bindingSets.Get(bindings, *m_jumpFloodLayout);
            if (set != nullptr)
            {
                DrawFullscreen(context, m_context.pipelines.Get(m_jumpFloodPipeline), set, &constants,
                               sizeof(constants));
            }
        });
        std::swap(source, destination);
    }

    OutlineConstants constants;
    constants.color = settings.color;
    constants.occludedColor = settings.occludedColor;
    constants.outputToImage = glm::vec2(static_cast<float>(image.width) / static_cast<float>(target.width),
                                        static_cast<float>(image.height) / static_cast<float>(target.height));
    constants.thickness = settings.thickness;
    constants.isOutputSrgb = nvrhi::getFormatInfo(m_outputFormat).isSRGB ? 1u : 0u;
    constants.isSeparating = isSeparating ? 1u : 0u;
    const rendercore::RdgTextureId sceneDepth = gbuffer.depth;
    rendercore::RdgPassBuilder composite = graph.AddPass("OutlineComposite", RdgPassKind::Raster);
    composite.Read(source, RdgAccess::PixelShaderRead);
    composite.Read(sceneDepth, RdgAccess::PixelShaderRead);
    composite.Read(selection, RdgAccess::PixelShaderRead);
    composite.Read(identity, RdgAccess::PixelShaderRead);
    composite.Color({.texture = output, .load = RdgLoad::Keep});
    composite.Execute([this, source, sceneDepth, selection, identity, constants](const rendercore::RdgPassContext& context) {
        nvrhi::BindingSetDesc bindings;
        bindings.addItem(nvrhi::BindingSetItem::Texture_SRV(kSeedsSlot, &context.GetTexture(source)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kSceneDepthSlot, &context.GetTexture(sceneDepth)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kSelectionDepthSlot, &context.GetTexture(selection)))
            .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(constants)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kIdentitySlot, &context.GetTexture(identity)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(bindings, *m_compositeLayout);
        if (set != nullptr)
        {
            DrawFullscreen(context, m_context.pipelines.Get(m_compositePipeline), set, &constants, sizeof(constants));
        }
    });
}

} // namespace reality::renderer
