// Merged passes and GPU timings on the GPU, with synchronization validation.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"

#include <RealityCore/Log/ILogSink.h>
#include <RealityCore/Log/LogRecord.h>
#include <RealityCore/Log/Logger.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgCompiler.h>
#include <RealityRenderCore/RDG/RdgExecutor.h>
#include <RealityRenderCore/RDG/RdgGpuTimer.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Transient/TransientResourcePool.h>

#include <nvrhi/nvrhi.h>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace reality;
using namespace reality::rendercore;

namespace
{

constexpr std::uint32_t kSize = 16;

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

// Three raster passes into the same color and depth, which can be merged, among others that cannot.
struct Scene
{
    explicit Scene(nvrhi::IDevice& usedDevice)
        : device(usedDevice)
        , screen(CreateTarget(device, "Screen"))
        , side(CreateTarget(device, "SideOut"))
    {
        computeLayout = CreateLayout(device, nvrhi::ShaderType::Compute, {nvrhi::BindingLayoutItem::Texture_UAV(0)});
        solidLayout = CreateLayout(device, nvrhi::ShaderType::Pixel,
                                   {nvrhi::BindingLayoutItem::PushConstants(0, sizeof(nvrhi::Color))});
        sampleLayout = CreateLayout(device, nvrhi::ShaderType::Pixel, {nvrhi::BindingLayoutItem::Texture_SRV(1)});
        nvrhi::ComputePipelineDesc desc;
        desc.CS = LoadShader(device, "WriteCS", nvrhi::ShaderType::Compute);
        desc.bindingLayouts.push_back(computeLayout);
        write = device.createComputePipeline(desc);
    }

    static nvrhi::TextureHandle CreateTarget(nvrhi::IDevice& device, const char* name)
    {
        nvrhi::TextureDesc desc;
        desc.width = kSize;
        desc.height = kSize;
        desc.format = nvrhi::Format::RGBA8_UNORM;
        desc.initialState = nvrhi::ResourceStates::CopyDest;
        desc.keepInitialState = true;
        desc.debugName = name;
        return device.createTexture(desc);
    }

    void Dispatch(const RdgPassContext& context, RdgTextureId target)
    {
        nvrhi::BindingSetDesc bindings;
        bindings.addItem(nvrhi::BindingSetItem::Texture_UAV(0, &context.GetTexture(target)));
        nvrhi::ComputeState state;
        state.pipeline = write;
        const nvrhi::BindingSetHandle set = device.createBindingSet(bindings, computeLayout);
        state.bindings = {set};
        context.GetCommandList().setComputeState(state);
        context.GetCommandList().dispatch(kSize / 8, kSize / 8);
    }

    // Additive over what is there, inside of a rectangle.
    void Draw(const RdgPassContext& context, nvrhi::GraphicsPipelineHandle& pipeline, const char* pixelShader,
              nvrhi::IBindingLayout* layout, nvrhi::IBindingSet* bindings, const nvrhi::Rect& rect,
              const nvrhi::Color* color)
    {
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        if (!pipeline)
        {
            nvrhi::GraphicsPipelineDesc desc;
            desc.VS = LoadShader(device, "FullscreenVS", nvrhi::ShaderType::Vertex);
            desc.PS = LoadShader(device, pixelShader, nvrhi::ShaderType::Pixel);
            desc.bindingLayouts.push_back(layout);
            desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
            // The triangle is always at the same depth.
            desc.renderState.depthStencilState.depthTestEnable = true;
            desc.renderState.depthStencilState.depthWriteEnable = true;
            desc.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::GreaterOrEqual;
            auto& blend = desc.renderState.blendState.targets[0];
            blend.blendEnable = true;
            blend.srcBlend = nvrhi::BlendFactor::One;
            blend.destBlend = nvrhi::BlendFactor::One;
            blend.srcBlendAlpha = nvrhi::BlendFactor::One;
            blend.destBlendAlpha = nvrhi::BlendFactor::One;
            pipeline = device.createGraphicsPipeline(desc, framebuffer.getFramebufferInfo());
        }
        REQUIRE(pipeline);

        nvrhi::GraphicsState state;
        state.pipeline = pipeline;
        state.framebuffer = &framebuffer;
        state.bindings = {bindings};
        state.viewport.addViewport(framebuffer.getFramebufferInfo().getViewport());
        state.viewport.addScissorRect(rect);
        context.GetCommandList().setGraphicsState(state);
        if (color != nullptr)
        {
            context.GetCommandList().setPushConstants(color, sizeof(*color));
        }
        context.GetCommandList().draw(nvrhi::DrawArguments().setVertexCount(3));
    }

    void Solid(const RdgPassContext& context, const nvrhi::Rect& rect, const nvrhi::Color& color)
    {
        nvrhi::BindingSetDesc bindings;
        bindings.addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(color)));
        const nvrhi::BindingSetHandle set = device.createBindingSet(bindings, solidLayout);
        Draw(context, solid, "SolidPS", solidLayout, set, rect, &color);
    }

    void Declare(RenderGraph& graph)
    {
        graph.Reset();
        const RdgTextureId screenId = graph.ImportTexture("Screen", *screen);
        const RdgTextureId sideOut = graph.ImportTexture("SideOut", *side);
        RdgTextureDesc desc;
        desc.width = kSize;
        desc.height = kSize;
        desc.format = nvrhi::Format::RGBA8_UNORM;
        const RdgTextureId gradient = graph.CreateTexture("Gradient", desc);
        const RdgTextureId color = graph.CreateTexture("Color", desc);
        const RdgTextureId other = graph.CreateTexture("Side", desc);
        desc.format = nvrhi::Format::D32;
        const RdgTextureId depth = graph.CreateTexture("Depth", desc);

        graph.AddPass("Gradient", RdgPassKind::Compute)
            .Write(gradient, RdgAccess::Uav, RdgLoad::Discard)
            .Execute([this, gradient](const RdgPassContext& context) { Dispatch(context, gradient); });
        graph.AddPass("Left", RdgPassKind::Raster)
            .Color({.texture = color, .load = RdgLoad::Clear})
            .Depth({.texture = depth, .load = RdgLoad::Clear})
            .Execute([this](const RdgPassContext& context) {
                Solid(context, nvrhi::Rect(0, 8, 0, kSize), nvrhi::Color(1.0f, 0.0f, 0.0f, 1.0f));
            });
        graph.AddPass("Right", RdgPassKind::Raster)
            .Color({.texture = color})
            .Depth({.texture = depth})
            .Execute([this](const RdgPassContext& context) {
                Solid(context, nvrhi::Rect(4, kSize, 0, kSize), nvrhi::Color(0.0f, 1.0f, 0.0f, 1.0f));
            });
        graph.AddPass("Side", RdgPassKind::Compute)
            .Write(other, RdgAccess::Uav, RdgLoad::Discard)
            .Execute([this, other](const RdgPassContext& context) { Dispatch(context, other); });
        graph.AddPass("Sample", RdgPassKind::Raster)
            .Read(gradient, RdgAccess::PixelShaderRead)
            .Color({.texture = color})
            .Depth({.texture = depth})
            .Execute([this, gradient](const RdgPassContext& context) {
                nvrhi::BindingSetDesc bindings;
                bindings.addItem(nvrhi::BindingSetItem::Texture_SRV(1, &context.GetTexture(gradient)));
                const nvrhi::BindingSetHandle set = device.createBindingSet(bindings, sampleLayout);
                Draw(context, sample, "SamplePS", sampleLayout, set, nvrhi::Rect(0, kSize, 8, kSize), nullptr);
            });
        graph.AddPass("CopyColor", RdgPassKind::Copy)
            .Read(color, RdgAccess::CopyRead)
            .Write(screenId, RdgAccess::CopyWrite, RdgLoad::Discard)
            .Execute([color, screenId](const RdgPassContext& context) {
                context.GetCommandList().copyTexture(&context.GetTexture(screenId), {}, &context.GetTexture(color),
                                                     {});
            });
        graph.AddPass("CopySide", RdgPassKind::Copy)
            .Read(other, RdgAccess::CopyRead)
            .Write(sideOut, RdgAccess::CopyWrite, RdgLoad::Discard)
            .Execute([other, sideOut](const RdgPassContext& context) {
                context.GetCommandList().copyTexture(&context.GetTexture(sideOut), {}, &context.GetTexture(other),
                                                     {});
            });
    }

    nvrhi::IDevice& device;
    nvrhi::TextureHandle screen;
    nvrhi::TextureHandle side;
    nvrhi::BindingLayoutHandle computeLayout;
    nvrhi::BindingLayoutHandle solidLayout;
    nvrhi::BindingLayoutHandle sampleLayout;
    nvrhi::ComputePipelineHandle write;
    nvrhi::GraphicsPipelineHandle solid;
    nvrhi::GraphicsPipelineHandle sample;
};

// Everything that renders the scene.
struct Renderer
{
    explicit Renderer(rhi::Device& usedDevice)
        : device(usedDevice)
        , scene(usedDevice.GetNvrhi())
        , commandList(usedDevice.GetNvrhi().createCommandList())
        , pool(usedDevice)
        , timer(usedDevice)
        , executor(usedDevice, pool, &timer)
    {
    }

    void Render()
    {
        scene.Declare(graph);
        compiler.Compile(graph, RdgCompileOptions::FromCVars(), compiled);
        commandList->open();
        REQUIRE(executor.Execute(graph, compiled, *commandList));
        commandList->close();
        device.GetNvrhi().executeCommandList(commandList);
    }

    // The timings are the ones of the groups of the current graph.
    void CheckTimings() const
    {
        const auto timings = timer.GetTimings();
        REQUIRE(timings.size() == compiled.groups.size());
        float total = 0.0f;
        for (std::size_t i = 0; i < timings.size(); ++i)
        {
            const RdgPassGroup& group = compiled.groups[i];
            const RdgPassId first = compiled.passes[group.firstPass];
            CHECK(std::string_view(timings[i].name) == graph.GetPasses()[static_cast<std::size_t>(first)].name);
            CHECK(timings[i].passCount == group.passCount);
            CHECK(timings[i].milliseconds >= 0.0f);
            CHECK(timings[i].milliseconds < 1000.0f);
            total += timings[i].milliseconds;
        }
        // MoltenVK may give zero: Metal only has timestamps at the limits of its encoders.
        if (!device.GetCaps().isPortabilitySubset)
        {
            CHECK(total > 0.0f);
        }
    }

    std::vector<std::byte> ReadScreen()
    {
        rhi::TextureReadback readback(device);
        commandList->open();
        REQUIRE(readback.Record(*commandList, *scene.screen));
        commandList->close();
        device.GetNvrhi().executeCommandList(commandList);
        readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        REQUIRE(device.WaitIdle());
        return ReadBack(readback);
    }

    rhi::Device& device;
    Scene scene;
    nvrhi::CommandListHandle commandList;
    TransientResourcePool pool;
    RdgGpuTimer timer;
    RdgExecutor executor;
    RenderGraph graph;
    RdgCompiler compiler;
    RdgCompiledGraph compiled;
};

class CollectingSink final : public core::ILogSink
{
public:
    void Write(const core::LogRecord& record) override
    {
        if (record.m_message.find("no timer queries left") != std::string_view::npos)
        {
            ++timerWarnings;
        }
        if (record.m_level >= core::LogLevel::Error)
        {
            errors.emplace_back(record.m_message);
        }
    }
    void Flush() override {}

    int timerWarnings = 0;
    std::vector<std::string> errors;
};

} // namespace

TEST_CASE("Merged passes draw the same image as apart")
{
    RunValidated([](rhi::Device& device) {
        ScopedCVar merge("r.RDG.MergePasses", true);
        Renderer renderer(device);
        std::array<std::vector<std::byte>, 2> images;
        for (const bool isMerged : {true, false})
        {
            CAPTURE(isMerged);
            merge.Set(isMerged);
            for (int frame = 0; frame < 3; ++frame)
            {
                renderer.Render();
            }
            CHECK(renderer.compiled.passes.size() == 7);
            CHECK(renderer.compiled.groups.size() == (isMerged ? 5u : 7u));
            images[isMerged ? 0 : 1] = renderer.ReadScreen();
            CHECK(renderer.timer.GetTimings().empty()); // The CVar is off.
        }
        CHECK(images[0] == images[1]);

        for (const std::uint32_t y : {0u, 7u, 8u, kSize - 1})
        {
            for (const std::uint32_t x : {0u, 3u, 4u, 7u, 8u, kSize - 1})
            {
                CAPTURE(x);
                CAPTURE(y);
                const Pixel expected{static_cast<std::uint8_t>(x < 8 ? 255 : 0),
                                     static_cast<std::uint8_t>(x >= 4 ? 255 : 0),
                                     static_cast<std::uint8_t>(y >= 8 ? y : 0), 255};
                CHECK(At(images[0], kSize, x, y) == expected);
            }
        }
    });
}

TEST_CASE("The GPU time of each group arrives in later graphs")
{
    RunValidated([](rhi::Device& device) {
        ScopedCVar timings("r.RDG.GpuTimings", true);
        ScopedCVar merge("r.RDG.MergePasses", true);
        Renderer renderer(device);
        for (const bool isMerged : {true, false})
        {
            CAPTURE(isMerged);
            merge.Set(isMerged);
            renderer.Render();
            REQUIRE(device.WaitIdle());
            renderer.Render();
            REQUIRE(device.WaitIdle());
            renderer.Render();
            renderer.CheckTimings();
        }

        // Without waiting: queries are only reused when the GPU is done with them.
        for (int frame = 0; frame < 32; ++frame)
        {
            renderer.Render();
        }
        REQUIRE(device.WaitIdle());
        renderer.Render();
        renderer.CheckTimings();

        timings.Set(false);
        renderer.Render();
        CHECK(renderer.timer.GetTimings().empty());
        timings.Set(true);
        REQUIRE(device.WaitIdle());
        renderer.Render();
        REQUIRE(device.WaitIdle());
        renderer.Render();
        renderer.CheckTimings();
    });
}

TEST_CASE("Without timer queries left, the rest of the groups are not measured, with one warning")
{
    const ScopedCVar validation("r.Device.Validation", std::int32_t{2});
    const ScopedCVar timings("r.RDG.GpuTimings", true);
    const auto sink = std::make_shared<CollectingSink>();
    core::Logger::Get().AddSink(sink);
    rhi::DeviceMessageCounters counters;
    rhi::DeviceDesc desc;
    desc.messageCounters = &counters;
    {
        const std::unique_ptr<rhi::Device> device = rhi::Device::Create(desc);
        REQUIRE(device);
        // NVRHI has 256 for the whole device: leave two.
        std::vector<nvrhi::TimerQueryHandle> taken(254);
        for (nvrhi::TimerQueryHandle& query : taken)
        {
            query = device->GetNvrhi().createTimerQuery();
            REQUIRE(query);
        }
        Renderer renderer(*device);
        for (int frame = 0; frame < 4; ++frame)
        {
            renderer.Render();
            REQUIRE(device->WaitIdle());
        }
        renderer.Render();
        CHECK(renderer.timer.GetTimings().size() == 2);
        CHECK(device->WaitIdle());
    }
    core::Logger::Get().RemoveSink(sink.get());

    CHECK(sink->timerWarnings == 1);
    // NVRHI reports as an error the only request that failed. Nothing from the validation layers.
    CHECK(counters.errors == 1);
    REQUIRE(sink->errors.size() == 1);
    CHECK(sink->errors[0].find("Insufficient query pool space") != std::string::npos);
}
