// A frame of several passes on the GPU, with synchronization validation and reading back the pixels.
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

#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reality;
using namespace reality::rendercore;

namespace
{

constexpr std::uint32_t kSize = 16;
constexpr int kFrames = 12;

nvrhi::ShaderHandle LoadShader(nvrhi::IDevice& device, const char* entry, nvrhi::ShaderType type)
{
    std::ifstream file(std::string(REALITY_SHADER_OUTPUT_DIR "/Test/RdgTest.") + entry + ".spv",
                       std::ios::binary);
    const std::vector<char> code{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    REQUIRE_FALSE(code.empty());
    return device.createShader(nvrhi::ShaderDesc().setShaderType(type).setEntryName(entry), code.data(),
                               code.size());
}

nvrhi::BindingLayoutHandle CreateLayout(nvrhi::IDevice& device, nvrhi::ShaderType visibility,
                                        std::initializer_list<nvrhi::BindingLayoutItem> items)
{
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = visibility;
    desc.bindingOffsets.shaderResource = 0;
    desc.bindingOffsets.sampler = 0;
    desc.bindingOffsets.constantBuffer = 0;
    desc.bindingOffsets.unorderedAccess = 0;
    for (const nvrhi::BindingLayoutItem& item : items)
    {
        desc.addItem(item);
    }
    return device.createBindingLayout(desc);
}

nvrhi::TextureHandle CreateTarget(nvrhi::IDevice& device, const char* name, std::uint32_t mipLevels,
                                  bool keepInitialState)
{
    nvrhi::TextureDesc desc;
    desc.width = kSize;
    desc.height = kSize;
    desc.mipLevels = mipLevels;
    desc.format = nvrhi::Format::RGBA8_UNORM;
    desc.isRenderTarget = true;
    desc.initialState = nvrhi::ResourceStates::ShaderResource;
    desc.keepInitialState = keepInitialState;
    desc.debugName = name;
    return device.createTexture(desc);
}

// Pipelines of the frame. The composite one needs a framebuffer, so it is made by the first pass that draws.
struct Pipelines
{
    explicit Pipelines(nvrhi::IDevice& usedDevice)
        : device(usedDevice)
    {
        computeLayout = CreateLayout(device, nvrhi::ShaderType::Compute, {nvrhi::BindingLayoutItem::Texture_UAV(0)});
        compositeLayout = CreateLayout(device, nvrhi::ShaderType::Pixel,
                                       {nvrhi::BindingLayoutItem::Texture_SRV(1),
                                        nvrhi::BindingLayoutItem::Texture_SRV(2)});
        write = CreateCompute("WriteCS");
        increment = CreateCompute("IncrementCS");
    }

    nvrhi::ComputePipelineHandle CreateCompute(const char* entry)
    {
        nvrhi::ComputePipelineDesc desc;
        desc.CS = LoadShader(device, entry, nvrhi::ShaderType::Compute);
        desc.bindingLayouts.push_back(computeLayout);
        return device.createComputePipeline(desc);
    }

    void Dispatch(const RdgPassContext& context, nvrhi::IComputePipeline* pipeline, RdgTextureId target)
    {
        nvrhi::BindingSetDesc bindings;
        bindings.addItem(nvrhi::BindingSetItem::Texture_UAV(0, &context.GetTexture(target)));
        const nvrhi::BindingSetHandle set = device.createBindingSet(bindings, computeLayout);
        nvrhi::ComputeState state;
        state.pipeline = pipeline;
        state.bindings = {set};
        context.GetCommandList().setComputeState(state);
        context.GetCommandList().dispatch(kSize / 8, kSize / 8);
    }

    void Composite(const RdgPassContext& context, RdgTextureId color, RdgTextureId depth)
    {
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        if (!composite)
        {
            nvrhi::GraphicsPipelineDesc desc;
            desc.VS = LoadShader(device, "FullscreenVS", nvrhi::ShaderType::Vertex);
            desc.PS = LoadShader(device, "CompositePS", nvrhi::ShaderType::Pixel);
            desc.bindingLayouts.push_back(compositeLayout);
            desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
            // Passes only where the depth of the prepass is smaller than the 0.5 of the triangle.
            desc.renderState.depthStencilState.depthTestEnable = true;
            desc.renderState.depthStencilState.depthWriteEnable = false;
            desc.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Greater;
            composite = device.createGraphicsPipeline(desc, framebuffer.getFramebufferInfo());
        }
        REQUIRE(composite);

        nvrhi::BindingSetDesc bindings;
        bindings.addItem(nvrhi::BindingSetItem::Texture_SRV(1, &context.GetTexture(color)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(2, &context.GetTexture(depth)));
        const nvrhi::BindingSetHandle set = device.createBindingSet(bindings, compositeLayout);
        nvrhi::GraphicsState state;
        state.pipeline = composite;
        state.framebuffer = &framebuffer;
        state.bindings = {set};
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        context.GetCommandList().setGraphicsState(state);
        context.GetCommandList().draw(nvrhi::DrawArguments().setVertexCount(3));
    }

    nvrhi::IDevice& device;
    nvrhi::BindingLayoutHandle computeLayout;
    nvrhi::BindingLayoutHandle compositeLayout;
    nvrhi::ComputePipelineHandle write;
    nvrhi::ComputePipelineHandle increment;
    nvrhi::GraphicsPipelineHandle composite;
};

struct Imported
{
    nvrhi::TextureHandle screen;  // Tracked by NVRHI.
    nvrhi::TextureHandle mips;    // Tracked by NVRHI.
    nvrhi::TextureHandle manual;  // With known states.
    nvrhi::TextureHandle unused;  // With known states, and no pass.
    nvrhi::TextureHandle cleared; // Written through automatic barriers.
};

RdgTextureDesc TargetDesc(nvrhi::Format format = nvrhi::Format::RGBA8_UNORM)
{
    RdgTextureDesc desc;
    desc.width = kSize;
    desc.height = kSize;
    desc.format = format;
    return desc;
}

void DeclareFrame(RenderGraph& graph, Pipelines& pipelines, const Imported& imported)
{
    graph.Reset();
    constexpr RdgExternalStates kRead{nvrhi::ResourceStates::ShaderResource,
                                      nvrhi::ResourceStates::ShaderResource};
    const RdgTextureId screen = graph.ImportTexture("Screen", *imported.screen);
    const RdgTextureId mips = graph.ImportTexture("Mips", *imported.mips);
    const RdgTextureId manual = graph.ImportTexture("Manual", *imported.manual, kRead);
    static_cast<void>(graph.ImportTexture(
        "Unused", *imported.unused,
        {nvrhi::ResourceStates::ShaderResource, nvrhi::ResourceStates::ShaderResource}));
    const RdgTextureId cleared = graph.ImportTexture("Cleared", *imported.cleared);

    const RdgTextureId depth = graph.CreateTexture("Depth", TargetDesc(nvrhi::Format::D32));
    const RdgTextureId gradient = graph.CreateTexture("Gradient", TargetDesc());
    const RdgTextureId color = graph.CreateTexture("Color", TargetDesc());
    const RdgTextureId lost = graph.CreateTexture("Lost", TargetDesc());

    graph.AddPass("DepthPrepass", RdgPassKind::Raster)
        .Depth({.texture = depth, .load = RdgLoad::Clear, .clearDepth = 0.25f});
    graph.AddPass("Gradient", RdgPassKind::Compute)
        .Write(gradient, RdgAccess::Uav, RdgLoad::Discard)
        .Execute([&pipelines, gradient](const RdgPassContext& context) {
            pipelines.Dispatch(context, pipelines.write, gradient);
        });
    graph.AddPass("Increment", RdgPassKind::Compute)
        .Write(gradient, RdgAccess::Uav, RdgLoad::Keep)
        .Execute([&pipelines, gradient](const RdgPassContext& context) {
            pipelines.Dispatch(context, pipelines.increment, gradient);
        });
    graph.AddPass("Culled", RdgPassKind::Compute)
        .Write(lost, RdgAccess::Uav, RdgLoad::Discard)
        .Execute([](const RdgPassContext&) { FAIL_CHECK("A culled pass ran"); });
    graph.AddPass("Composite", RdgPassKind::Raster)
        .Read(gradient, RdgAccess::PixelShaderRead)
        .Read(depth, RdgAccess::PixelShaderRead)
        .Depth({.texture = depth, .isReadOnly = true})
        .Color({.texture = color, .load = RdgLoad::Clear})
        .Execute([&pipelines, gradient, depth](const RdgPassContext& context) {
            pipelines.Composite(context, gradient, depth);
        });
    graph.AddPass("Present", RdgPassKind::Copy)
        .Read(color, RdgAccess::CopyRead)
        .Write(screen, RdgAccess::CopyWrite, RdgLoad::Discard)
        .Execute([color, screen](const RdgPassContext& context) {
            context.GetCommandList().copyTexture(&context.GetTexture(screen), {}, &context.GetTexture(color), {});
        });
    // Written twice in CopyDest: only a full barrier orders the two copies.
    graph.AddPass("PresentAgain", RdgPassKind::Copy)
        .Read(color, RdgAccess::CopyRead)
        .Write(screen, RdgAccess::CopyWrite, RdgLoad::Keep)
        .Execute([color, screen](const RdgPassContext& context) {
            context.GetCommandList().copyTexture(&context.GetTexture(screen), {}, &context.GetTexture(color), {});
        });
    graph.AddPass("ManualCopy", RdgPassKind::Copy)
        .Read(screen, RdgAccess::CopyRead)
        .Write(manual, RdgAccess::CopyWrite, RdgLoad::Discard)
        .Execute([screen, manual](const RdgPassContext& context) {
            context.GetCommandList().copyTexture(&context.GetTexture(manual), {}, &context.GetTexture(screen), {});
        });

    graph.AddPass("ClearMip0", RdgPassKind::Raster)
        .Color({.texture = mips, .load = RdgLoad::Clear, .clearColor = nvrhi::Color(1.0f, 0.0f, 1.0f, 1.0f)});
    graph.AddPass("CopyMip", RdgPassKind::Copy)
        .Read(mips, RdgAccess::CopyRead, {0, 1, 0, 1})
        .Write(mips, RdgAccess::CopyWrite, RdgLoad::Discard, {1, 1, 0, 1})
        .Execute([mips](const RdgPassContext& context) {
            const nvrhi::TextureSlice source = nvrhi::TextureSlice().setSize(kSize / 2, kSize / 2, 1);
            context.GetCommandList().copyTexture(&context.GetTexture(mips),
                                                 nvrhi::TextureSlice(source).setMipLevel(1),
                                                 &context.GetTexture(mips), source);
        });

    graph.AddPass("External", RdgPassKind::Compute)
        .Write(cleared, RdgAccess::CopyWrite, RdgLoad::Discard)
        .Flags(RdgPassFlags::AutomaticBarriers)
        .Execute([cleared](const RdgPassContext& context) {
            context.GetCommandList().clearTextureFloat(&context.GetTexture(cleared), nvrhi::AllSubresources,
                                                       nvrhi::Color(0.0f, 1.0f, 0.0f, 1.0f));
        });
    // Also in CopyDest, over what the automatic barriers left: another full barrier.
    graph.AddPass("AfterExternal", RdgPassKind::Copy)
        .Read(screen, RdgAccess::CopyRead)
        .Write(cleared, RdgAccess::CopyWrite, RdgLoad::Keep)
        .Execute([screen, cleared](const RdgPassContext& context) {
            const nvrhi::TextureSlice corner = nvrhi::TextureSlice().setSize(1, 1, 1);
            context.GetCommandList().copyTexture(&context.GetTexture(cleared), corner,
                                                 &context.GetTexture(screen),
                                                 nvrhi::TextureSlice(corner).setOrigin(3, 5));
        });
}

using Pixel = std::array<std::uint8_t, 4>;

std::vector<std::byte> ReadBack(rhi::TextureReadback& readback)
{
    std::vector<std::byte> bytes(readback.GetLayout().GetByteSize());
    REQUIRE(readback.Read(bytes));
    return bytes;
}

Pixel At(const std::vector<std::byte>& bytes, std::uint32_t width, std::uint32_t x, std::uint32_t y)
{
    Pixel pixel;
    for (std::size_t i = 0; i < pixel.size(); ++i)
    {
        pixel[i] = static_cast<std::uint8_t>(bytes[(y * width + x) * 4 + i]);
    }
    return pixel;
}

} // namespace

TEST_CASE("Several frames of a graph run without validation errors and draw what they declare")
{
    RunValidated([](rhi::Device& device) {
        nvrhi::IDevice& gpu = device.GetNvrhi();
        Pipelines pipelines(gpu);
        Imported imported{CreateTarget(gpu, "Screen", 1, true), CreateTarget(gpu, "Mips", 2, true),
                          CreateTarget(gpu, "Manual", 1, false), CreateTarget(gpu, "Unused", 1, false),
                          CreateTarget(gpu, "Cleared", 1, true)};
        const nvrhi::CommandListHandle commandList = gpu.createCommandList();

        // The textures with known states must really be in them before the first graph.
        commandList->open();
        for (nvrhi::ITexture* texture : {imported.manual.Get(), imported.unused.Get()})
        {
            commandList->beginTrackingTextureState(texture, nvrhi::AllSubresources,
                                                   nvrhi::ResourceStates::Common);
            commandList->setTextureState(texture, nvrhi::AllSubresources, nvrhi::ResourceStates::ShaderResource);
        }
        commandList->close();
        gpu.executeCommandList(commandList);

        TransientResourcePool pool(device);
        RdgExecutor executor(device, pool);
        RenderGraph graph;
        RdgCompiler compiler;
        RdgCompiledGraph compiled;
        rhi::TextureReadback screen(device);
        rhi::TextureReadback manual(device);
        rhi::TextureReadback mip(device);
        rhi::TextureReadback cleared(device);
        std::uint64_t allocatedBytes = 0;

        for (int frame = 0; frame < kFrames; ++frame)
        {
            CAPTURE(frame);
            if (frame == kFrames / 2)
            {
                executor.ReleaseFramebuffers();
                pool.ReleaseUnused();
                CHECK(pool.GetStats().allocatedBytes == 0);
            }
            DeclareFrame(graph, pipelines, imported);
            compiler.Compile(graph, RdgCompileOptions::FromCVars(), compiled);
            CHECK(compiled.culledPassCount == 1);

            commandList->open();
            REQUIRE(executor.Execute(graph, compiled, *commandList));
            // Automatic barriers are on again.
            REQUIRE(screen.Record(*commandList, *imported.screen));
            REQUIRE(cleared.Record(*commandList, *imported.cleared));
            REQUIRE(mip.Record(*commandList, *imported.mips, nvrhi::TextureSlice().setMipLevel(1)));
            commandList->beginTrackingTextureState(imported.manual, nvrhi::AllSubresources,
                                                   nvrhi::ResourceStates::ShaderResource);
            REQUIRE(manual.Record(*commandList, *imported.manual));
            commandList->setTextureState(imported.manual, nvrhi::AllSubresources,
                                         nvrhi::ResourceStates::ShaderResource);
            commandList->commitBarriers();
            commandList->close();
            gpu.executeCommandList(commandList);
            for (rhi::TextureReadback* readback : {&screen, &manual, &mip, &cleared})
            {
                readback->MarkSubmitted(nvrhi::CommandQueue::Graphics);
            }
            REQUIRE(device.WaitIdle());

            // Depth, gradient and color live at the same time, so none shares, and all are kept between frames.
            CHECK(pool.GetStats().resourceCount == 3);
            CHECK(pool.GetStats().usedBytes == pool.GetStats().requestedBytes);
            CHECK(pool.GetStats().allocatedBytes >= pool.GetStats().usedBytes);
            if (frame > 0 && frame != kFrames / 2)
            {
                CHECK(pool.GetStats().allocatedBytes == allocatedBytes);
            }
            allocatedBytes = pool.GetStats().allocatedBytes;

            // Red and green are the coordinates; blue, the depth of 0.25 plus the increment of 64/255.
            const std::vector<std::byte> pixels = ReadBack(screen);
            for (const std::uint32_t y : {0u, 5u, kSize - 1})
            {
                for (const std::uint32_t x : {0u, 7u, kSize - 1})
                {
                    const Pixel pixel = At(pixels, kSize, x, y);
                    CHECK(pixel[0] == x);
                    CHECK(pixel[1] == y);
                    CHECK(pixel[2] >= 127);
                    CHECK(pixel[2] <= 128);
                    CHECK(pixel[3] == 255);
                }
            }
            CHECK(ReadBack(manual) == pixels);
            CHECK(At(ReadBack(mip), kSize / 2, 3, 3) == Pixel{255, 0, 255, 255});
            const std::vector<std::byte> external = ReadBack(cleared);
            CHECK(At(external, kSize, 0, 0) == At(pixels, kSize, 3, 5));
            CHECK(At(external, kSize, 1, 1) == Pixel{0, 255, 0, 255});
        }
    });
}
