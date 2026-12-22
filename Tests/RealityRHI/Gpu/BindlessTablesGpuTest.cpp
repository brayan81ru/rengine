#include "ValidatedDevice.h"

#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Resources/TextureSubresourceData.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <ShaderLayouts/Test/BindlessTest.h>

#include <doctest/doctest.h>
#include <nvrhi/nvrhi.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>
#include <memory>
#include <numeric>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

using namespace reality::rhi;

namespace
{

constexpr std::uint32_t kTextureCount = 1000;
// Entries after those of the 2D textures: see BindlessTest.hlsl.
constexpr std::uint32_t kExtraCount = 4;
constexpr std::uint32_t kGroupSize = 64;

// The push constants of BindlessTest.hlsl.
struct Constants
{
    std::uint32_t count;
};
static_assert(reality::shaderlayout::Test::BindlessTest::Constants::Matches<Constants>());

using Color = std::array<std::uint8_t, 4>;
using Float4 = std::array<float, 4>;

// Different for each number below 65536.
Color ColorOf(std::uint32_t number)
{
    return {static_cast<std::uint8_t>(number & 0xff), static_cast<std::uint8_t>(number >> 8),
            static_cast<std::uint8_t>((number * 7) & 0xff), 255};
}

bool IsColor(const Float4& value, const Color& color)
{
    for (std::size_t i = 0; i < 4; ++i)
    {
        if (std::abs(value[i] * 255.0f - static_cast<float>(color[i])) > 0.5f)
        {
            return false;
        }
    }
    return true;
}

std::uint32_t ValueOf(BindlessTextureIndex index)
{
    return static_cast<std::uint32_t>(index);
}

std::uint32_t ValueOf(BindlessBufferIndex index)
{
    return static_cast<std::uint32_t>(index);
}

nvrhi::TextureDesc TextureDescOf(std::uint32_t size = 1)
{
    nvrhi::TextureDesc desc;
    desc.format = nvrhi::Format::RGBA8_UNORM;
    desc.width = size;
    desc.height = size;
    desc.debugName = "Bindless test texture";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    return desc;
}

void Upload(ResourceUploader& uploader, nvrhi::ITexture& texture, std::span<const Color> texels,
            std::uint32_t slice = 0, std::uint32_t mip = 0)
{
    TextureSubresourceData data;
    data.texels = std::as_bytes(texels);
    data.arraySlice = slice;
    data.mipLevel = mip;
    REQUIRE(uploader.UploadTexture(texture, data));
}

// A 1x1 texture of one color. The uploader must be submitted before it is read.
nvrhi::TextureHandle CreateColorTexture(Device& device, ResourceUploader& uploader, std::uint32_t number)
{
    const nvrhi::TextureHandle texture = device.GetNvrhi().createTexture(TextureDescOf());
    REQUIRE(texture);
    const Color color = ColorOf(number);
    Upload(uploader, *texture, std::span(&color, 1));
    return texture;
}

nvrhi::BufferDesc RawBufferDesc(std::uint64_t size)
{
    return nvrhi::BufferDesc()
        .setByteSize(size)
        .setCanHaveRawViews(true)
        .setDebugName("Bindless test buffer")
        .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
}

std::vector<char> ReadShader()
{
    std::ifstream file(REALITY_SHADER_OUTPUT_DIR "/Test/BindlessTest.main.spv", std::ios::binary);
    REQUIRE(file);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// Runs BindlessTest.hlsl over up to maxEntries indices.
class ReadPass
{
public:
    ReadPass(Device& device, const BindlessTables& tables, std::uint32_t maxEntries)
        : m_device(device)
        , m_tables(tables)
        , m_samplers(device)
    {
        nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
        const std::vector<char> code = ReadShader();
        const nvrhi::ShaderHandle shader = nvrhiDevice.createShader(
            nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Compute).setEntryName("main"),
            code.data(), code.size());
        REQUIRE(shader);

        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.visibility = nvrhi::ShaderType::Compute;
        // The slots are the bindings of the shader.
        layoutDesc.bindingOffsets.shaderResource = 0;
        layoutDesc.bindingOffsets.sampler = 0;
        layoutDesc.bindingOffsets.constantBuffer = 0;
        layoutDesc.bindingOffsets.unorderedAccess = 0;
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0))
            .addItem(nvrhi::BindingLayoutItem::Sampler(1))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(2))
            .addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(Constants)));
        const nvrhi::BindingLayoutHandle layout = nvrhiDevice.createBindingLayout(layoutDesc);
        REQUIRE(layout);

        nvrhi::ComputePipelineDesc pipelineDesc;
        pipelineDesc.CS = shader;
        tables.AddLayouts(pipelineDesc.bindingLayouts);
        pipelineDesc.bindingLayouts.push_back(layout);
        m_pipeline = nvrhiDevice.createComputePipeline(pipelineDesc);
        REQUIRE(m_pipeline);

        m_indices = nvrhiDevice.createBuffer(
            nvrhi::BufferDesc()
                .setByteSize(maxEntries * sizeof(std::uint32_t))
                .setStructStride(sizeof(std::uint32_t))
                .setDebugName("Bindless test indices")
                .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource));
        m_output = nvrhiDevice.createBuffer(
            nvrhi::BufferDesc()
                .setByteSize(maxEntries * sizeof(Float4))
                .setStructStride(sizeof(Float4))
                .setCanHaveUAVs(true)
                .setDebugName("Bindless test output")
                .enableAutomaticStateTracking(nvrhi::ResourceStates::UnorderedAccess));
        REQUIRE(m_indices);
        REQUIRE(m_output);

        const nvrhi::SamplerHandle sampler =
            m_samplers.Get(nvrhi::SamplerDesc().setAllFilters(false));
        REQUIRE(sampler);
        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(0, m_indices))
            .addItem(nvrhi::BindingSetItem::Sampler(1, sampler))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(2, m_output))
            .addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(Constants)));
        m_set = nvrhiDevice.createBindingSet(setDesc, layout);
        REQUIRE(m_set);
    }

    // indices: those of the 2D textures and the kExtraCount of the rest.
    void Record(nvrhi::ICommandList& commands, std::span<const std::uint32_t> indices,
                BufferReadback& readback)
    {
        REQUIRE(indices.size() >= kExtraCount);
        commands.writeBuffer(m_indices, indices.data(), indices.size_bytes());
        nvrhi::ComputeState state;
        state.pipeline = m_pipeline;
        m_tables.AddSets(state.bindings);
        state.bindings.push_back(m_set);
        commands.setComputeState(state);
        const Constants constants{static_cast<std::uint32_t>(indices.size() - kExtraCount)};
        commands.setPushConstants(&constants, sizeof(constants));
        commands.dispatch((static_cast<std::uint32_t>(indices.size()) + kGroupSize - 1) / kGroupSize);
        REQUIRE(readback.Record(commands, *m_output,
                                nvrhi::BufferRange(0, indices.size() * sizeof(Float4))));
    }

    // Records, executes and waits.
    std::vector<Float4> Run(std::span<const std::uint32_t> indices)
    {
        BufferReadback readback(m_device);
        const nvrhi::CommandListHandle commands = m_device.GetNvrhi().createCommandList();
        commands->open();
        Record(*commands, indices, readback);
        commands->close();
        m_device.GetNvrhi().executeCommandList(commands);
        readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        REQUIRE(m_device.WaitIdle());
        return Read(readback);
    }

    static std::vector<Float4> Read(BufferReadback& readback)
    {
        REQUIRE(readback.IsReady());
        std::vector<Float4> values(static_cast<std::size_t>(readback.GetByteSize()) / sizeof(Float4));
        REQUIRE(readback.Read(std::as_writable_bytes(std::span(values))));
        return values;
    }

private:
    Device& m_device;
    const BindlessTables& m_tables;
    SamplerCache m_samplers;
    nvrhi::ComputePipelineHandle m_pipeline;
    nvrhi::BufferHandle m_indices;
    nvrhi::BufferHandle m_output;
    nvrhi::BindingSetHandle m_set;
};

std::uint32_t RefCount(nvrhi::IResource& resource)
{
    resource.AddRef();
    return static_cast<std::uint32_t>(resource.Release());
}

// false, with a message, on devices such as MoltenVK without Metal argument buffers of tier 2.
bool HasRoom(const BindlessTables& tables, std::uint32_t textures)
{
    if (tables.GetTextureCapacity() > textures)
    {
        return true;
    }
    MESSAGE("Skipped: the bindless table of textures holds only ", tables.GetTextureCapacity());
    return false;
}

} // namespace

TEST_CASE("Bindless: a shader samples 1000 textures by index")
{
    RunValidated([](Device& device) {
        const std::unique_ptr<BindlessTables> tables = BindlessTables::Create(device);
        REQUIRE(tables);
        if (!HasRoom(*tables, kTextureCount + 8))
        {
            return;
        }
        nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
        ResourceUploader uploader(device);

        std::vector<std::uint32_t> added;
        for (std::uint32_t i = 0; i < kTextureCount; ++i)
        {
            const nvrhi::TextureHandle texture = CreateColorTexture(device, uploader, i);
            const BindlessTextureIndex index = tables->Add(*texture);
            REQUIRE(index != BindlessTextureIndex::Invalid);
            added.push_back(ValueOf(index));
            // The handle is dropped here: the table keeps the texture alive.
        }

        // One more 2D entry: only the second mip of a texture.
        nvrhi::TextureDesc mipDesc = TextureDescOf(2);
        mipDesc.mipLevels = 2;
        const nvrhi::TextureHandle mips = nvrhiDevice.createTexture(mipDesc);
        const std::array<Color, 4> firstMip{ColorOf(2000), ColorOf(2000), ColorOf(2000), ColorOf(2000)};
        const Color secondMip = ColorOf(2001);
        Upload(uploader, *mips, firstMip);
        Upload(uploader, *mips, std::span(&secondMip, 1), 0, 1);
        const BindlessTextureIndex mipIndex = tables->Add(*mips, nvrhi::TextureSubresourceSet(1, 1, 0, 1));
        REQUIRE(mipIndex != BindlessTextureIndex::Invalid);

        nvrhi::TextureDesc arrayDesc = TextureDescOf();
        arrayDesc.dimension = nvrhi::TextureDimension::Texture2DArray;
        arrayDesc.arraySize = 2;
        const nvrhi::TextureHandle array = nvrhiDevice.createTexture(arrayDesc);
        const Color layers[2] = {ColorOf(3000), ColorOf(3001)};
        Upload(uploader, *array, std::span(&layers[0], 1), 0);
        Upload(uploader, *array, std::span(&layers[1], 1), 1);

        nvrhi::TextureDesc volumeDesc = TextureDescOf();
        volumeDesc.dimension = nvrhi::TextureDimension::Texture3D;
        volumeDesc.depth = 2;
        const nvrhi::TextureHandle volume = nvrhiDevice.createTexture(volumeDesc);
        const Color slices[2] = {ColorOf(4000), ColorOf(4001)};
        Upload(uploader, *volume, slices);

        nvrhi::TextureDesc cubeDesc = TextureDescOf();
        cubeDesc.dimension = nvrhi::TextureDimension::TextureCube;
        cubeDesc.arraySize = 6;
        const nvrhi::TextureHandle cube = nvrhiDevice.createTexture(cubeDesc);
        for (std::uint32_t face = 0; face < 6; ++face)
        {
            const Color color = ColorOf(5000 + face);
            Upload(uploader, *cube, std::span(&color, 1), face);
        }

        const Float4 bufferValue{0.25f, -2.0f, 1000.5f, 42.0f};
        const nvrhi::BufferHandle buffer = nvrhiDevice.createBuffer(RawBufferDesc(sizeof(bufferValue)));
        REQUIRE(uploader.UploadBuffer(*buffer, std::as_bytes(std::span(bufferValue))));
        REQUIRE(uploader.Submit());

        std::vector<std::uint32_t> order(kTextureCount);
        std::iota(order.begin(), order.end(), 0u);
        std::shuffle(order.begin(), order.end(), std::mt19937(27));
        std::vector<std::uint32_t> indices;
        for (const std::uint32_t i : order)
        {
            indices.push_back(added[i]);
        }
        indices.push_back(ValueOf(mipIndex));
        indices.push_back(ValueOf(tables->Add(*array)));
        indices.push_back(ValueOf(tables->Add(*volume)));
        indices.push_back(ValueOf(tables->Add(*cube)));
        indices.push_back(ValueOf(tables->Add(*buffer)));
        CHECK(std::count(indices.begin(), indices.end(), 0u) == 0);

        ReadPass pass(device, *tables, static_cast<std::uint32_t>(indices.size()));
        const std::vector<Float4> values = pass.Run(indices);
        REQUIRE(values.size() == indices.size());

        std::uint32_t wrong = 0;
        for (std::uint32_t i = 0; i < kTextureCount; ++i)
        {
            if (!IsColor(values[i], ColorOf(order[i])))
            {
                ++wrong;
            }
        }
        CHECK(wrong == 0);
        CHECK(IsColor(values[kTextureCount], secondMip));
        CHECK(IsColor(values[kTextureCount + 1], layers[1]));
        CHECK(IsColor(values[kTextureCount + 2], slices[1]));
        CHECK(IsColor(values[kTextureCount + 3], ColorOf(5000)));
        CHECK(std::memcmp(values[kTextureCount + 4].data(), bufferValue.data(), sizeof(Float4)) == 0);
    });
}

TEST_CASE("Bindless: tables change while frames are in flight")
{
    for (const std::int32_t framesInFlight : {1, 3})
    {
        CAPTURE(framesInFlight);
        const ScopedCVar count("r.FramesInFlight", framesInFlight);
        const ScopedCVar maxTextures("r.Bindless.MaxTextures", std::int32_t{64});
        RunValidated([](Device& device) {
            constexpr std::uint32_t kLive = 24;
            constexpr std::uint32_t kReplaced = 6;
            constexpr std::uint32_t kFrames = 40;
            const std::unique_ptr<BindlessTables> tables = BindlessTables::Create(device);
            REQUIRE(tables);
            ResourceUploader uploader(device);
            FramesInFlight frames(device);

            struct Entry
            {
                std::uint32_t index = 0;
                std::uint32_t number = 0;
            };
            std::deque<Entry> live;
            std::uint32_t nextNumber = 0;
            const auto add = [&] {
                const nvrhi::TextureHandle texture = CreateColorTexture(device, uploader, nextNumber);
                const BindlessTextureIndex index = tables->Add(*texture);
                REQUIRE(index != BindlessTextureIndex::Invalid);
                live.push_back({ValueOf(index), nextNumber++});
            };

            // Lists and readbacks of all the frames, so none waits for the GPU before the end.
            std::vector<std::unique_ptr<BufferReadback>> readbacks;
            std::vector<std::vector<std::uint32_t>> numbers;
            std::set<std::uint32_t> used;
            ReadPass pass(device, *tables, kLive + kExtraCount);
            const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
            for (std::uint32_t i = 0; i < kLive; ++i)
            {
                add();
            }
            for (std::uint32_t frame = 0; frame < kFrames; ++frame)
            {
                REQUIRE(frames.Begin());
                tables->BeginFrame(frames);
                REQUIRE(uploader.Submit());

                std::vector<std::uint32_t> indices;
                numbers.emplace_back();
                for (const Entry& entry : live)
                {
                    indices.push_back(entry.index);
                    numbers.back().push_back(entry.number);
                    used.insert(entry.index);
                }
                indices.resize(kLive + kExtraCount, 0); // Invalid: the shader must not read them.

                readbacks.push_back(std::make_unique<BufferReadback>(device));
                commands->open();
                pass.Record(*commands, indices, *readbacks.back());
                commands->close();

                // Released and replaced before the frame that reads them is even submitted.
                for (std::uint32_t i = 0; i < kReplaced; ++i)
                {
                    tables->Release(BindlessTextureIndex{live.front().index});
                    live.pop_front();
                    add();
                }
                REQUIRE(uploader.Submit());

                device.GetNvrhi().executeCommandList(commands);
                readbacks.back()->MarkSubmitted(nvrhi::CommandQueue::Graphics);
                frames.End();
            }
            REQUIRE(device.WaitIdle());

            // Indices were reused: without it, the table would have run out.
            CHECK(used.size() < 64);
            CHECK(kLive + kFrames * kReplaced > 64);
            for (std::uint32_t frame = 0; frame < kFrames; ++frame)
            {
                CAPTURE(frame);
                const std::vector<Float4> values = ReadPass::Read(*readbacks[frame]);
                for (std::uint32_t i = 0; i < kLive; ++i)
                {
                    CAPTURE(i);
                    CHECK(IsColor(values[i], ColorOf(numbers[frame][i])));
                }
            }
        });
    }
}

TEST_CASE("Bindless: a released resource is kept until the GPU cannot read it")
{
    RunValidated([](Device& device) {
        const std::unique_ptr<BindlessTables> tables = BindlessTables::Create(device);
        REQUIRE(tables);
        FramesInFlight frames(device);
        const nvrhi::TextureHandle texture = device.GetNvrhi().createTexture(TextureDescOf());
        const nvrhi::BufferHandle buffer = device.GetNvrhi().createBuffer(RawBufferDesc(16));
        const std::uint32_t textureRefs = RefCount(*texture);
        const std::uint32_t bufferRefs = RefCount(*buffer);

        const BindlessTextureIndex textureIndex = tables->Add(*texture);
        const BindlessBufferIndex bufferIndex = tables->Add(*buffer);
        CHECK(RefCount(*texture) == textureRefs + 1);
        CHECK(RefCount(*buffer) == bufferRefs + 1);
        tables->Release(textureIndex);
        tables->Release(bufferIndex);
        tables->Release(BindlessTextureIndex::Invalid);
        tables->Release(BindlessBufferIndex::Invalid);
        for (std::uint32_t frame = 1; frame <= FramesInFlight::kMaxCount; ++frame)
        {
            REQUIRE(frames.Begin());
            tables->BeginFrame(frames);
            frames.End();
        }
        CHECK(RefCount(*texture) == textureRefs + 1);
        CHECK(RefCount(*buffer) == bufferRefs + 1);
        REQUIRE(frames.Begin());
        tables->BeginFrame(frames);
        frames.End();
        CHECK(RefCount(*texture) == textureRefs);
        CHECK(RefCount(*buffer) == bufferRefs);
    });
}

TEST_CASE("Bindless: resources are added from several threads")
{
    RunValidated([](Device& device) {
        constexpr std::uint32_t kThreads = 4;
        constexpr std::uint32_t kPerThread = 64;
        constexpr std::uint32_t kCount = kThreads * kPerThread;
        const std::unique_ptr<BindlessTables> tables = BindlessTables::Create(device);
        REQUIRE(tables);
        if (!HasRoom(*tables, kCount))
        {
            return;
        }
        ResourceUploader uploader(device);
        std::vector<nvrhi::TextureHandle> textures;
        std::vector<nvrhi::BufferHandle> buffers;
        for (std::uint32_t i = 0; i < kCount; ++i)
        {
            textures.push_back(CreateColorTexture(device, uploader, i));
            buffers.push_back(device.GetNvrhi().createBuffer(RawBufferDesc(16)));
        }
        REQUIRE(uploader.Submit());

        std::vector<std::uint32_t> textureIndices(kCount);
        std::vector<std::uint32_t> bufferIndices(kCount);
        std::vector<std::thread> threads;
        for (std::uint32_t thread = 0; thread < kThreads; ++thread)
        {
            threads.emplace_back([&, thread] {
                for (std::uint32_t i = thread * kPerThread; i < (thread + 1) * kPerThread; ++i)
                {
                    textureIndices[i] = ValueOf(tables->Add(*textures[i]));
                    bufferIndices[i] = ValueOf(tables->Add(*buffers[i]));
                }
            });
        }
        for (std::thread& thread : threads)
        {
            thread.join();
        }
        const std::set<std::uint32_t> uniqueTextures(textureIndices.begin(), textureIndices.end());
        const std::set<std::uint32_t> uniqueBuffers(bufferIndices.begin(), bufferIndices.end());
        CHECK(uniqueTextures.size() == kCount);
        CHECK(uniqueBuffers.size() == kCount);
        CHECK(uniqueTextures.count(0) == 0);
        CHECK(uniqueBuffers.count(0) == 0);

        std::vector<std::uint32_t> indices = textureIndices;
        indices.resize(kCount + kExtraCount, 0);
        ReadPass pass(device, *tables, kCount + kExtraCount);
        const std::vector<Float4> values = pass.Run(indices);
        for (std::uint32_t i = 0; i < kCount; ++i)
        {
            CAPTURE(i);
            CHECK(IsColor(values[i], ColorOf(i)));
        }
    });
}

TEST_CASE("Bindless: a full table rejects resources until one is reusable")
{
    const ScopedCVar maxTextures("r.Bindless.MaxTextures", std::int32_t{4});
    const ScopedCVar maxBuffers("r.Bindless.MaxBuffers", std::int32_t{2});
    RunValidated([](Device& device) {
        const std::unique_ptr<BindlessTables> tables = BindlessTables::Create(device);
        REQUIRE(tables);
        CHECK(tables->GetTextureCapacity() == 4);
        CHECK(tables->GetBufferCapacity() == 2);
        const nvrhi::TextureHandle texture = device.GetNvrhi().createTexture(TextureDescOf());
        const nvrhi::BufferHandle buffer = device.GetNvrhi().createBuffer(RawBufferDesc(16));

        std::array<BindlessTextureIndex, 3> indices{};
        for (BindlessTextureIndex& index : indices)
        {
            index = tables->Add(*texture);
            CHECK(index != BindlessTextureIndex::Invalid);
        }
        const std::uint32_t refs = RefCount(*texture);
        CHECK(tables->Add(*texture) == BindlessTextureIndex::Invalid);
        CHECK(tables->Add(*texture) == BindlessTextureIndex::Invalid);
        CHECK(RefCount(*texture) == refs);
        CHECK(tables->Add(*buffer) != BindlessBufferIndex::Invalid);
        CHECK(tables->Add(*buffer) == BindlessBufferIndex::Invalid);

        FramesInFlight frames(device);
        tables->Release(indices[1]);
        for (std::uint32_t frame = 1; frame <= FramesInFlight::kMaxCount; ++frame)
        {
            REQUIRE(frames.Begin());
            tables->BeginFrame(frames);
            CHECK(tables->Add(*texture) == BindlessTextureIndex::Invalid);
            frames.End();
        }
        REQUIRE(frames.Begin());
        tables->BeginFrame(frames);
        CHECK(tables->Add(*texture) == indices[1]);
        frames.End();
    });
}

TEST_CASE("Bindless: tables too small are not created")
{
    const ScopedCVar maxTextures("r.Bindless.MaxTextures", std::int32_t{1});
    RunValidated([](Device& device) { CHECK_FALSE(BindlessTables::Create(device)); });
}

TEST_CASE("Bindless: invalid resources are rejected")
{
    RunValidated([](Device& device) {
        using nvrhi::TextureDimension;
        using nvrhi::TextureSubresourceSet;
        const std::unique_ptr<BindlessTables> tables = BindlessTables::Create(device);
        REQUIRE(tables);
        nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
        const auto isRejected = [&](nvrhi::ITexture& texture,
                                    TextureSubresourceSet subresources = nvrhi::AllSubresources,
                                    TextureDimension dimension = TextureDimension::Unknown) {
            return tables->Add(texture, subresources, dimension) == BindlessTextureIndex::Invalid;
        };

        nvrhi::TextureDesc desc = TextureDescOf(4);
        desc.mipLevels = 3;
        const nvrhi::TextureHandle plain = nvrhiDevice.createTexture(desc);
        nvrhi::TextureDesc targetDesc = TextureDescOf(4);
        targetDesc.isShaderResource = false;
        targetDesc.isRenderTarget = true;
        const nvrhi::TextureHandle target = nvrhiDevice.createTexture(targetDesc);
        nvrhi::TextureDesc cubeDesc = TextureDescOf();
        cubeDesc.dimension = TextureDimension::TextureCubeArray;
        cubeDesc.arraySize = 12;
        const nvrhi::TextureHandle cubes = nvrhiDevice.createTexture(cubeDesc);
        cubeDesc.dimension = TextureDimension::TextureCube;
        cubeDesc.arraySize = 6;
        const nvrhi::TextureHandle cube = nvrhiDevice.createTexture(cubeDesc);
        nvrhi::TextureDesc volumeDesc = TextureDescOf(4);
        volumeDesc.dimension = TextureDimension::Texture3D;
        volumeDesc.depth = 4;
        const nvrhi::TextureHandle volume = nvrhiDevice.createTexture(volumeDesc);

        CHECK(isRejected(*target));
        CHECK(isRejected(*plain, TextureSubresourceSet(3, 1, 0, 1)));
        CHECK(isRejected(*plain, TextureSubresourceSet(1, 3, 0, 1)));
        CHECK(isRejected(*plain, TextureSubresourceSet(0, 0, 0, 1)));
        CHECK(isRejected(*plain, TextureSubresourceSet(0, 1, 1, 1)));
        CHECK(isRejected(*plain, TextureSubresourceSet(0, 1, 0, 2)));
        CHECK(isRejected(*plain, nvrhi::AllSubresources, TextureDimension::Texture3D));
        CHECK(isRejected(*plain, nvrhi::AllSubresources, TextureDimension::TextureCube));
        CHECK(isRejected(*plain, nvrhi::AllSubresources, TextureDimension::Texture1D));
        CHECK(isRejected(*volume, nvrhi::AllSubresources, TextureDimension::Texture2D));
        CHECK(isRejected(*volume, nvrhi::AllSubresources, TextureDimension::Texture2DArray));
        CHECK(isRejected(*plain, nvrhi::AllSubresources, TextureDimension::Texture2DArray));
        CHECK(isRejected(*cubes)); // Bindless.hlsli has no array of cube arrays.
        // The validation of NVRHI only lets cube arrays be seen as 2D arrays.
        CHECK(isRejected(*cubes, TextureSubresourceSet(0, 1, 6, 6), TextureDimension::TextureCube));
        CHECK(isRejected(*cubes, TextureSubresourceSet(0, 1, 7, 1), TextureDimension::Texture2D));
        CHECK(isRejected(*cube, TextureSubresourceSet(0, 1, 0, 5), TextureDimension::TextureCube));

        // Valid views of the same textures, for the validation layers to check.
        CHECK_FALSE(isRejected(*plain, TextureSubresourceSet(1, TextureSubresourceSet::AllMipLevels, 0, 1)));
        CHECK_FALSE(isRejected(*cubes, nvrhi::AllSubresources, TextureDimension::Texture2DArray));
        CHECK_FALSE(isRejected(*cube, nvrhi::AllSubresources, TextureDimension::Texture2DArray));
        CHECK_FALSE(isRejected(*volume));

        const nvrhi::BufferHandle noRawViews = nvrhiDevice.createBuffer(
            RawBufferDesc(16).setCanHaveRawViews(false));
        const nvrhi::BufferHandle volatileBuffer =
            nvrhiDevice.createBuffer(nvrhi::BufferDesc()
                                         .setByteSize(16)
                                         .setIsConstantBuffer(true)
                                         .setIsVolatile(true)
                                         .setMaxVersions(4)
                                         .setCanHaveRawViews(true)
                                         .setDebugName("Volatile"));
        REQUIRE(volatileBuffer);
        CHECK(tables->Add(*noRawViews) == BindlessBufferIndex::Invalid);
        CHECK(tables->Add(*volatileBuffer) == BindlessBufferIndex::Invalid);
    });
}

TEST_CASE("Bindless: tables are destroyed with work pending on the GPU")
{
    RunValidated([](Device& device) {
        ResourceUploader uploader(device);
        BufferReadback readback(device);
        const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
        std::unique_ptr<BindlessTables> tables = BindlessTables::Create(device);
        REQUIRE(tables);
        std::vector<std::uint32_t> indices;
        {
            const nvrhi::TextureHandle texture = CreateColorTexture(device, uploader, 1);
            indices.push_back(ValueOf(tables->Add(*texture)));
        }
        indices.resize(1 + kExtraCount, 0);
        REQUIRE(uploader.Submit());
        {
            ReadPass pass(device, *tables, 1 + kExtraCount);
            commands->open();
            pass.Record(*commands, indices, readback);
            commands->close();
            device.GetNvrhi().executeCommandList(commands);
            readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        }
        tables.reset();
        CHECK(IsColor(ReadPass::Read(readback)[0], ColorOf(1)));
    });
}
