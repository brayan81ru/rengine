// Transient resources that share memory on the GPU: the same results with and without aliasing.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"

#include <RealityRHI/Resources/BufferReadback.h>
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
#include <cstring>
#include <span>
#include <vector>

using namespace reality;
using namespace reality::rendercore;

namespace
{

constexpr std::uint32_t kSize = 128;
constexpr std::uint32_t kLargeSize = 768; // 2.25 MiB in RGBA8: larger than the heaps of this test.
constexpr std::uint32_t kWords = 1024;
constexpr int kSteps = 3;
constexpr int kFrames = 4;

struct Outputs
{
    std::array<nvrhi::TextureHandle, kSteps> colors;
    std::array<nvrhi::BufferHandle, kSteps> words;
    nvrhi::TextureHandle large;
};

RdgTextureDesc Desc(std::uint32_t size, nvrhi::Format format)
{
    RdgTextureDesc desc;
    desc.width = size;
    desc.height = size;
    desc.format = format;
    return desc;
}

nvrhi::TextureHandle CreateOutput(nvrhi::IDevice& device, std::uint32_t size, nvrhi::Format format)
{
    nvrhi::TextureDesc desc;
    desc.width = size;
    desc.height = size;
    desc.format = format;
    desc.initialState = nvrhi::ResourceStates::CopyDest;
    desc.keepInitialState = true;
    desc.debugName = "Output";
    return device.createTexture(desc);
}

nvrhi::BufferHandle CreateOutputBuffer(nvrhi::IDevice& device)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = kWords * sizeof(std::uint32_t);
    desc.initialState = nvrhi::ResourceStates::CopyDest;
    desc.keepInitialState = true;
    desc.debugName = "OutputWords";
    return device.createBuffer(desc);
}

nvrhi::Color ColorOfStep(int step)
{
    return nvrhi::Color(step == 0 ? 1.0f : 0.0f, step == 1 ? 1.0f : 0.0f, step == 2 ? 1.0f : 0.0f, 1.0f);
}

// Each step clears textures of a format of its own, fills a buffer and copies them out. Nothing of a step is
// used in the following ones, so they can share memory.
//
// The last use of the scratch resources is a write, which no barrier of NVRHI makes available: without the
// full barrier of TransientResource::isReusingMemory, synchronization validation reports the next user.
void DeclareSteps(RenderGraph& graph, const Outputs& outputs, std::vector<std::uint32_t>& data)
{
    constexpr std::array<nvrhi::Format, kSteps> kFormats{
        nvrhi::Format::RGBA8_UNORM, nvrhi::Format::BGRA8_UNORM, nvrhi::Format::R10G10B10A2_UNORM};
    graph.Reset();
    for (int step = 0; step < kSteps; ++step)
    {
        const RdgTextureId color = graph.CreateTexture("StepColor", Desc(kSize, kFormats[step]));
        const RdgTextureId depth = graph.CreateTexture("StepDepth", Desc(kSize, nvrhi::Format::D32));
        const RdgBufferId words = graph.CreateBuffer("StepWords", {.byteSize = kWords * sizeof(std::uint32_t)});
        const RdgTextureId scratch = graph.CreateTexture("StepScratch", Desc(kSize, kFormats[step]));
        // Of a size of its own, so that different buffers also write the same bytes.
        const RdgBufferId scratchWords = graph.CreateBuffer(
            "StepScratchWords",
            {.byteSize = (kWords + 16 * static_cast<std::uint32_t>(step)) * sizeof(std::uint32_t)});
        const RdgTextureId colorOut = graph.ImportTexture("ColorOut", *outputs.colors[step]);
        const RdgBufferId wordsOut = graph.ImportBuffer("WordsOut", *outputs.words[step]);

        graph.AddPass("Draw", RdgPassKind::Raster)
            .Color({.texture = color, .load = RdgLoad::Clear, .clearColor = ColorOfStep(step)})
            .Depth({.texture = depth, .load = RdgLoad::Clear, .clearDepth = 0.5f});
        graph.AddPass("Fill", RdgPassKind::Copy)
            .Write(words, RdgAccess::CopyWrite, RdgLoad::Discard)
            .Execute([words, step, &data](const RdgPassContext& context) {
                for (std::uint32_t i = 0; i < kWords; ++i)
                {
                    data[i] = static_cast<std::uint32_t>(step) * 100000 + i;
                }
                context.GetCommandList().writeBuffer(&context.GetBuffer(words), data.data(),
                                                     data.size() * sizeof(std::uint32_t));
            });
        graph.AddPass("CopyOut", RdgPassKind::Copy)
            .Read(color, RdgAccess::CopyRead)
            .Read(words, RdgAccess::CopyRead)
            .Write(colorOut, RdgAccess::CopyWrite, RdgLoad::Discard)
            .Write(wordsOut, RdgAccess::CopyWrite, RdgLoad::Discard)
            .Write(scratch, RdgAccess::CopyWrite, RdgLoad::Discard)
            .Write(scratchWords, RdgAccess::CopyWrite, RdgLoad::Discard)
            .Execute([color, words, colorOut, wordsOut, scratch, scratchWords](const RdgPassContext& context) {
                nvrhi::ICommandList& commandList = context.GetCommandList();
                commandList.copyTexture(&context.GetTexture(colorOut), {}, &context.GetTexture(color), {});
                commandList.copyBuffer(&context.GetBuffer(wordsOut), 0, &context.GetBuffer(words), 0,
                                       kWords * sizeof(std::uint32_t));
                commandList.copyTexture(&context.GetTexture(scratch), {}, &context.GetTexture(color), {});
                commandList.copyBuffer(&context.GetBuffer(scratchWords), 0, &context.GetBuffer(words), 0,
                                       kWords * sizeof(std::uint32_t));
            });
    }

    const RdgTextureId large = graph.CreateTexture("Large", Desc(kLargeSize, nvrhi::Format::RGBA8_UNORM));
    const RdgTextureId largeOut = graph.ImportTexture("LargeOut", *outputs.large);
    graph.AddPass("DrawLarge", RdgPassKind::Raster)
        .Color({.texture = large, .load = RdgLoad::Clear, .clearColor = nvrhi::Color(1.0f, 1.0f, 0.0f, 1.0f)});
    graph.AddPass("CopyLarge", RdgPassKind::Copy)
        .Read(large, RdgAccess::CopyRead)
        .Write(largeOut, RdgAccess::CopyWrite, RdgLoad::Discard)
        .Execute([large, largeOut](const RdgPassContext& context) {
            context.GetCommandList().copyTexture(&context.GetTexture(largeOut), {}, &context.GetTexture(large),
                                                 {});
        });
}

// Renders some frames and returns all the outputs of the last one, one after another.
std::vector<std::byte> Render(rhi::Device& device, const Outputs& outputs, bool isAliasing,
                              TransientMemoryStats& stats)
{
    const ScopedCVar aliasing("r.RDG.TransientAliasing", isAliasing);
    const ScopedCVar heapSize("r.RDG.TransientHeapSize", std::int32_t{1});
    nvrhi::IDevice& gpu = device.GetNvrhi();
    const nvrhi::CommandListHandle commandList = gpu.createCommandList();
    TransientResourcePool pool(device);
    RdgExecutor executor(device, pool);
    RenderGraph graph;
    RdgCompiler compiler;
    RdgCompiledGraph compiled;
    std::vector<std::uint32_t> data(kWords);
    std::vector<std::byte> result;
    const auto append = [&](auto& readback, std::size_t size) {
        result.resize(result.size() + size);
        REQUIRE(readback.Read(std::span(result).last(size)));
    };

    for (int frame = 0; frame < kFrames; ++frame)
    {
        CAPTURE(frame);
        result.clear();
        std::array<rhi::TextureReadback, kSteps> colors{rhi::TextureReadback(device), rhi::TextureReadback(device),
                                                        rhi::TextureReadback(device)};
        std::array<rhi::BufferReadback, kSteps> words{rhi::BufferReadback(device), rhi::BufferReadback(device),
                                                      rhi::BufferReadback(device)};
        rhi::TextureReadback large(device);

        DeclareSteps(graph, outputs, data);
        compiler.Compile(graph, RdgCompileOptions::FromCVars(), compiled);
        commandList->open();
        REQUIRE(executor.Execute(graph, compiled, *commandList));
        for (int step = 0; step < kSteps; ++step)
        {
            REQUIRE(colors[step].Record(*commandList, *outputs.colors[step]));
            REQUIRE(words[step].Record(*commandList, *outputs.words[step]));
        }
        REQUIRE(large.Record(*commandList, *outputs.large));
        commandList->close();
        gpu.executeCommandList(commandList);
        for (int step = 0; step < kSteps; ++step)
        {
            colors[step].MarkSubmitted(nvrhi::CommandQueue::Graphics);
            words[step].MarkSubmitted(nvrhi::CommandQueue::Graphics);
        }
        large.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        REQUIRE(device.WaitIdle());

        for (int step = 0; step < kSteps; ++step)
        {
            append(colors[step], colors[step].GetLayout().GetByteSize());
            append(words[step], kWords * sizeof(std::uint32_t));
        }
        append(large, large.GetLayout().GetByteSize());
        if (frame > 0)
        {
            CHECK(pool.GetStats().allocatedBytes == stats.allocatedBytes);
        }
        stats = pool.GetStats();
    }
    return result;
}

} // namespace

TEST_CASE("Aliased transient resources give the same results as with memory of their own")
{
    RunValidated([](rhi::Device& device) {
        nvrhi::IDevice& gpu = device.GetNvrhi();
        Outputs outputs;
        constexpr std::array<nvrhi::Format, kSteps> kFormats{
            nvrhi::Format::RGBA8_UNORM, nvrhi::Format::BGRA8_UNORM, nvrhi::Format::R10G10B10A2_UNORM};
        for (int step = 0; step < kSteps; ++step)
        {
            outputs.colors[step] = CreateOutput(gpu, kSize, kFormats[step]);
            outputs.words[step] = CreateOutputBuffer(gpu);
        }
        outputs.large = CreateOutput(gpu, kLargeSize, nvrhi::Format::RGBA8_UNORM);

        TransientMemoryStats aliased;
        TransientMemoryStats committed;
        const std::vector<std::byte> shared = Render(device, outputs, true, aliased);
        const std::vector<std::byte> own = Render(device, outputs, false, committed);
        CHECK(shared == own);

        // The first pixel of each step and of the large texture: nothing is black or left over.
        const std::size_t stepBytes = kSize * kSize * 4 + kWords * sizeof(std::uint32_t);
        REQUIRE(shared.size() == kSteps * stepBytes + std::size_t{kLargeSize} * kLargeSize * 4);
        CHECK(shared[0] == std::byte{255});             // Red of RGBA.
        CHECK(shared[stepBytes + 1] == std::byte{255}); // Green of BGRA.
        CHECK(shared[kSteps * stepBytes] == std::byte{255});
        std::uint32_t word = 0;
        std::memcpy(&word, shared.data() + 2 * stepBytes + kSize * kSize * 4 + 4, sizeof(word));
        CHECK(word == 200001);

        CHECK(aliased.resourceCount == 5 * kSteps + 1);
        CHECK(aliased.heapCount >= 2); // Textures and buffers apart.
        CHECK(aliased.usedBytes < aliased.requestedBytes);
        CHECK(committed.heapCount == 0);
        CHECK(committed.requestedBytes > aliased.usedBytes);
    });
}
