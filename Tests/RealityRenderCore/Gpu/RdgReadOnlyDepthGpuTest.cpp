// What may follow a pass with a read-only depth attachment. NVRHI stores also those attachments, which is a
// depth write of which its barriers out of DepthRead know nothing: synchronization validation reports the
// hazards, so every case only has to run without errors.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"

#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgCompiler.h>
#include <RealityRenderCore/RDG/RdgExecutor.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Transient/TransientResourcePool.h>

#include <nvrhi/nvrhi.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reality;
using namespace reality::rendercore;

namespace
{

constexpr std::uint32_t kSize = 16;
constexpr int kFrames = 3;
constexpr float kCleared = 0.25f;
constexpr float kDrawn = 0.5f; // The depth of FullscreenVS.

enum class Follower
{
    Copy,
    DepthWrite,
    Clear,
    ReadOnlyAgain,
    SampledAround,   // Shader reads before and after, in the state of the read-only attachment.
    ExternalState,   // Imported depth, taken to CopySource by the graph.
    TrackedByNvrhi,  // Imported depth, copied by the caller after the graph.
};

nvrhi::ShaderHandle LoadShader(nvrhi::IDevice& device, const char* entry, nvrhi::ShaderType type)
{
    std::ifstream file(std::string(REALITY_SHADER_OUTPUT_DIR "/Test/RdgTest.") + entry + ".spv",
                       std::ios::binary);
    const std::vector<char> code{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    REQUIRE_FALSE(code.empty());
    return device.createShader(nvrhi::ShaderDesc().setShaderType(type).setEntryName(entry), code.data(),
                               code.size());
}

// The pipelines are made by the first pass that needs each one, which has the framebuffer.
struct Pipelines
{
    explicit Pipelines(nvrhi::IDevice& usedDevice)
        : device(usedDevice)
    {
        nvrhi::BindingLayoutDesc desc;
        desc.visibility = nvrhi::ShaderType::Pixel;
        desc.bindingOffsets.shaderResource = 0;
        desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(1));
        sampleLayout = device.createBindingLayout(desc);
    }

    void Draw(const RdgPassContext& context, nvrhi::GraphicsPipelineHandle& pipeline,
              const nvrhi::GraphicsPipelineDesc& desc, const nvrhi::BindingSetVector& bindings)
    {
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        if (!pipeline)
        {
            pipeline = device.createGraphicsPipeline(desc, framebuffer.getFramebufferInfo());
        }
        REQUIRE(pipeline);
        nvrhi::GraphicsState state;
        state.pipeline = pipeline;
        state.framebuffer = &framebuffer;
        state.bindings = bindings;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        context.GetCommandList().setGraphicsState(state);
        context.GetCommandList().draw(nvrhi::DrawArguments().setVertexCount(3));
    }

    nvrhi::GraphicsPipelineDesc Desc()
    {
        nvrhi::GraphicsPipelineDesc desc;
        desc.VS = LoadShader(device, "FullscreenVS", nvrhi::ShaderType::Vertex);
        desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
        desc.renderState.depthStencilState.depthTestEnable = false;
        desc.renderState.depthStencilState.depthWriteEnable = false;
        return desc;
    }

    void DrawDepth(const RdgPassContext& context, bool isWriting)
    {
        nvrhi::GraphicsPipelineDesc desc = Desc();
        desc.renderState.depthStencilState.depthTestEnable = true;
        desc.renderState.depthStencilState.depthWriteEnable = isWriting;
        desc.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Always;
        Draw(context, isWriting ? depthWrite : depthRead, desc, {});
    }

    void Sample(const RdgPassContext& context, RdgTextureId depth)
    {
        nvrhi::GraphicsPipelineDesc desc = Desc();
        desc.PS = LoadShader(device, "SamplePS", nvrhi::ShaderType::Pixel);
        desc.bindingLayouts.push_back(sampleLayout);
        nvrhi::BindingSetDesc bindings;
        bindings.addItem(nvrhi::BindingSetItem::Texture_SRV(1, &context.GetTexture(depth)));
        const nvrhi::BindingSetHandle set = device.createBindingSet(bindings, sampleLayout);
        Draw(context, sample, desc, {set});
    }

    nvrhi::IDevice& device;
    nvrhi::BindingLayoutHandle sampleLayout;
    nvrhi::GraphicsPipelineHandle depthRead;
    nvrhi::GraphicsPipelineHandle depthWrite;
    nvrhi::GraphicsPipelineHandle sample;
};

nvrhi::TextureHandle CreateDepth(nvrhi::IDevice& device, const char* name, bool isTarget,
                                 nvrhi::ResourceStates state, bool keepInitialState = true)
{
    nvrhi::TextureDesc desc;
    desc.width = kSize;
    desc.height = kSize;
    desc.format = nvrhi::Format::D32;
    desc.isRenderTarget = isTarget;
    desc.initialState = state;
    desc.keepInitialState = keepInitialState;
    desc.debugName = name;
    return device.createTexture(desc);
}

RdgTextureDesc TargetDesc(nvrhi::Format format)
{
    RdgTextureDesc desc;
    desc.width = kSize;
    desc.height = kSize;
    desc.format = format;
    return desc;
}

void AddSample(RenderGraph& graph, Pipelines& pipelines, const char* name, RdgTextureId depth,
               RdgTextureId color)
{
    graph.AddPass(name, RdgPassKind::Raster)
        .Read(depth, RdgAccess::PixelShaderRead)
        .Color({.texture = color, .load = RdgLoad::Clear})
        .Flags(RdgPassFlags::NeverCull)
        .Execute([&pipelines, depth](const RdgPassContext& context) { pipelines.Sample(context, depth); });
}

void AddReadOnly(RenderGraph& graph, Pipelines& pipelines, const char* name, RdgTextureId depth)
{
    graph.AddPass(name, RdgPassKind::Raster)
        .Depth({.texture = depth, .isReadOnly = true})
        .Flags(RdgPassFlags::NeverCull | RdgPassFlags::NeverMerge)
        .Execute([&pipelines](const RdgPassContext& context) { pipelines.DrawDepth(context, false); });
}

void Declare(RenderGraph& graph, Pipelines& pipelines, Follower follower, nvrhi::ITexture& external,
             nvrhi::ITexture& result)
{
    graph.Reset();
    const bool isImported = follower == Follower::ExternalState || follower == Follower::TrackedByNvrhi;
    RdgExternalStates states;
    if (follower == Follower::ExternalState)
    {
        states = {nvrhi::ResourceStates::DepthWrite, nvrhi::ResourceStates::CopySource};
    }
    const RdgTextureId depth = isImported ? graph.ImportTexture("Depth", external, states)
                                          : graph.CreateTexture("Depth", TargetDesc(nvrhi::Format::D32));
    const RdgTextureId color = graph.CreateTexture("Color", TargetDesc(nvrhi::Format::RGBA8_UNORM));

    graph.AddPass("Prepass", RdgPassKind::Raster)
        .Depth({.texture = depth, .load = RdgLoad::Clear, .clearDepth = kCleared});
    if (follower == Follower::SampledAround)
    {
        AddSample(graph, pipelines, "SampleBefore", depth, color);
    }
    AddReadOnly(graph, pipelines, "ReadOnly", depth);

    if (follower == Follower::DepthWrite)
    {
        graph.AddPass("Write", RdgPassKind::Raster)
            .Depth({.texture = depth})
            .Execute([&pipelines](const RdgPassContext& context) { pipelines.DrawDepth(context, true); });
    }
    else if (follower == Follower::Clear)
    {
        graph.AddPass("ClearAgain", RdgPassKind::Raster)
            .Depth({.texture = depth, .load = RdgLoad::Clear, .clearDepth = kDrawn});
    }
    else if (follower == Follower::ReadOnlyAgain)
    {
        AddReadOnly(graph, pipelines, "ReadOnlyAgain", depth);
    }
    else if (follower == Follower::SampledAround)
    {
        AddSample(graph, pipelines, "SampleAfter", depth, color);
    }

    if (!isImported)
    {
        const RdgTextureId output = graph.ImportTexture("Result", result);
        graph.AddPass("Copy", RdgPassKind::Copy)
            .Read(depth, RdgAccess::CopyRead)
            .Write(output, RdgAccess::CopyWrite, RdgLoad::Discard)
            .Execute([depth, output](const RdgPassContext& context) {
                context.GetCommandList().copyTexture(&context.GetTexture(output), {}, &context.GetTexture(depth),
                                                     {});
            });
    }
}

void Run(Follower follower)
{
    for (const bool isAliasing : {true, false})
    {
        CAPTURE(isAliasing);
        const ScopedCVar aliasing("r.RDG.TransientAliasing", isAliasing);
        RunValidated([follower](rhi::Device& device) {
            nvrhi::IDevice& gpu = device.GetNvrhi();
            Pipelines pipelines(gpu);
            const bool isTracked = follower != Follower::ExternalState;
            const nvrhi::TextureHandle external =
                CreateDepth(gpu, "External depth", true, nvrhi::ResourceStates::DepthWrite, isTracked);
            const nvrhi::TextureHandle result =
                CreateDepth(gpu, "Depth result", false, nvrhi::ResourceStates::CopyDest);
            const nvrhi::CommandListHandle commandList = gpu.createCommandList();
            TransientResourcePool pool(device);
            RdgExecutor executor(device, pool);
            RenderGraph graph;
            RdgCompiler compiler;
            RdgCompiledGraph compiled;
            rhi::TextureReadback readback(device);

            // A texture with known states must really be in them before the first graph.
            if (!isTracked)
            {
                commandList->open();
                commandList->beginTrackingTextureState(external, nvrhi::AllSubresources,
                                                       nvrhi::ResourceStates::Common);
                commandList->setTextureState(external, nvrhi::AllSubresources, nvrhi::ResourceStates::DepthWrite);
                commandList->close();
                gpu.executeCommandList(commandList);
            }

            for (int frame = 0; frame < kFrames; ++frame)
            {
                CAPTURE(frame);
                Declare(graph, pipelines, follower, *external, *result);
                compiler.Compile(graph, RdgCompileOptions::FromCVars(), compiled);
                commandList->open();
                REQUIRE(executor.Execute(graph, compiled, *commandList));
                if (follower == Follower::ExternalState)
                {
                    commandList->beginTrackingTextureState(external, nvrhi::AllSubresources,
                                                           nvrhi::ResourceStates::CopySource);
                }
                if (follower == Follower::ExternalState || follower == Follower::TrackedByNvrhi)
                {
                    commandList->copyTexture(result, {}, external, {});
                }
                if (follower == Follower::ExternalState)
                {
                    // Back to the state in which the next graph expects it.
                    commandList->setTextureState(external, nvrhi::AllSubresources,
                                                 nvrhi::ResourceStates::DepthWrite);
                    commandList->commitBarriers();
                }
                REQUIRE(readback.Record(*commandList, *result));
                commandList->close();
                gpu.executeCommandList(commandList);
                readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
                REQUIRE(device.WaitIdle());

                std::vector<std::byte> bytes(readback.GetLayout().GetByteSize());
                REQUIRE(readback.Read(bytes));
                float depth = 0.0f;
                std::memcpy(&depth, bytes.data(), sizeof(depth));
                const bool isOverwritten = follower == Follower::DepthWrite || follower == Follower::Clear;
                CHECK(depth == (isOverwritten ? kDrawn : kCleared));
            }
        });
    }
}

} // namespace

TEST_CASE("Read-only depth, then a copy")
{
    Run(Follower::Copy);
}

TEST_CASE("Read-only depth, then depth writes")
{
    Run(Follower::DepthWrite);
}

TEST_CASE("Read-only depth, then a depth clear")
{
    Run(Follower::Clear);
}

TEST_CASE("Read-only depth twice in separate render passes")
{
    Run(Follower::ReadOnlyAgain);
}

TEST_CASE("Read-only depth between two passes that sample it")
{
    Run(Follower::SampledAround);
}

TEST_CASE("Read-only depth of an imported texture with a final state")
{
    Run(Follower::ExternalState);
}

TEST_CASE("Read-only depth of an imported texture, used by the caller after the graph")
{
    Run(Follower::TrackedByNvrhi);
}
