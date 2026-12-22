#include "ValidatedDevice.h"

#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRHI/Resources/TextureSubresourceData.h>

#include <doctest/doctest.h>
#include <nvrhi/nvrhi.h>
#include <nvrhi/utils.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <thread>
#include <vector>

using namespace reality::rhi;

namespace
{

using Bytes = std::vector<std::byte>;

Bytes Pattern(std::uint64_t size, std::uint32_t seed)
{
    Bytes bytes(static_cast<std::size_t>(size));
    for (std::size_t i = 0; i < bytes.size(); ++i)
    {
        bytes[i] = static_cast<std::byte>((i * 31 + (i >> 8) + seed * 7) & 0xff);
    }
    return bytes;
}

nvrhi::BufferHandle CreateBuffer(Device& device, std::uint64_t size,
                                 nvrhi::ResourceStates state = nvrhi::ResourceStates::ShaderResource)
{
    nvrhi::BufferHandle buffer = device.GetNvrhi().createBuffer(
        nvrhi::BufferDesc().setByteSize(size).setDebugName("Test buffer").enableAutomaticStateTracking(state));
    REQUIRE(buffer);
    return buffer;
}

nvrhi::TextureDesc TextureDescOf(nvrhi::Format format, std::uint32_t width, std::uint32_t height)
{
    nvrhi::TextureDesc desc;
    desc.format = format;
    desc.width = width;
    desc.height = height;
    desc.debugName = "Test texture";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    return desc;
}

void Execute(Device& device, nvrhi::ICommandList& commands)
{
    commands.close();
    device.GetNvrhi().executeCommandList(&commands);
}

Bytes ReadBuffer(Device& device, nvrhi::IBuffer& buffer, nvrhi::BufferRange range = nvrhi::EntireBuffer)
{
    BufferReadback readback(device);
    const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
    commands->open();
    REQUIRE(readback.Record(*commands, buffer, range));
    Execute(device, *commands);
    readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
    REQUIRE(device.WaitIdle());
    REQUIRE(readback.IsReady());
    Bytes bytes(static_cast<std::size_t>(readback.GetByteSize()));
    REQUIRE(readback.Read(bytes));
    return bytes;
}

Bytes ReadTexture(Device& device, nvrhi::ITexture& texture, const nvrhi::TextureSlice& region)
{
    TextureReadback readback(device);
    const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
    commands->open();
    REQUIRE(readback.Record(*commands, texture, region));
    Execute(device, *commands);
    readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
    REQUIRE(device.WaitIdle());
    Bytes bytes(static_cast<std::size_t>(readback.GetLayout().GetByteSize()));
    REQUIRE(readback.Read(bytes));
    return bytes;
}

nvrhi::TextureSlice Subresource(std::uint32_t mip, std::uint32_t slice, std::uint32_t z = 0)
{
    nvrhi::TextureSlice region;
    region.mipLevel = mip;
    region.arraySlice = slice;
    region.z = z;
    region.depth = 1;
    return region;
}

std::uint32_t SeedOf(std::uint32_t mip, std::uint32_t slice)
{
    return mip * 16 + slice + 1;
}

// Uploads every subresource, reads all of them back, then rewrites one and checks the rest again.
void CheckRoundTrip(Device& device, const nvrhi::TextureDesc& desc)
{
    const nvrhi::TextureHandle texture = device.GetNvrhi().createTexture(desc);
    REQUIRE(texture);
    const bool is3D = desc.dimension == nvrhi::TextureDimension::Texture3D;
    const std::uint32_t slices = is3D ? 1 : desc.arraySize;

    ResourceUploader uploader(device);
    const auto upload = [&](std::uint32_t mip, std::uint32_t slice, std::uint32_t seed) {
        const auto layout = TextureSubresourceLayout::ComputeMip(desc, mip);
        const Bytes texels = Pattern(layout.GetByteSize(), seed);
        TextureSubresourceData data;
        data.texels = texels;
        data.mipLevel = mip;
        data.arraySlice = slice;
        CHECK(uploader.UploadTexture(*texture, data));
    };
    const auto check = [&](std::uint32_t mip, std::uint32_t slice, std::uint32_t seed) {
        const auto layout = TextureSubresourceLayout::ComputeMip(desc, mip);
        const Bytes expected = Pattern(layout.GetByteSize(), seed);
        const auto sliceBytes = static_cast<std::size_t>(layout.GetSliceBytes());
        for (std::uint32_t z = 0; z < layout.sliceCount; ++z)
        {
            CAPTURE(mip);
            CAPTURE(slice);
            CAPTURE(z);
            const Bytes actual = ReadTexture(device, *texture, Subresource(mip, slice, z));
            REQUIRE(actual.size() == sliceBytes);
            CHECK(std::memcmp(actual.data(), expected.data() + z * sliceBytes, sliceBytes) == 0);
        }
    };

    for (std::uint32_t mip = 0; mip < desc.mipLevels; ++mip)
    {
        for (std::uint32_t slice = 0; slice < slices; ++slice)
        {
            upload(mip, slice, SeedOf(mip, slice));
        }
    }
    REQUIRE(uploader.Submit());
    for (std::uint32_t mip = 0; mip < desc.mipLevels; ++mip)
    {
        for (std::uint32_t slice = 0; slice < slices; ++slice)
        {
            check(mip, slice, SeedOf(mip, slice));
        }
    }

    const std::uint32_t rewritten = desc.mipLevels > 1 ? 1 : 0;
    upload(rewritten, slices - 1, 200);
    REQUIRE(uploader.Submit());
    for (std::uint32_t mip = 0; mip < desc.mipLevels; ++mip)
    {
        for (std::uint32_t slice = 0; slice < slices; ++slice)
        {
            const bool isRewritten = mip == rewritten && slice == slices - 1;
            check(mip, slice, isRewritten ? 200 : SeedOf(mip, slice));
        }
    }
}

} // namespace

TEST_CASE("Resources: buffer uploads are read back")
{
    RunValidated([](Device& device) {
        ResourceUploader uploader(device);
        for (const std::uint64_t size : {4ull, 65536ull, 65540ull, 5ull * 1024 * 1024})
        {
            CAPTURE(size);
            const nvrhi::BufferHandle buffer = CreateBuffer(device, size);
            const Bytes data = Pattern(size, 1);
            REQUIRE(uploader.UploadBuffer(*buffer, data));
            CHECK(uploader.GetPendingBytes() == size);
            REQUIRE(uploader.Submit());
            CHECK(uploader.GetPendingBytes() == 0);
            CHECK(ReadBuffer(device, *buffer) == data);
        }

        // With offsets, small and large, keeping the rest; a range is read back.
        constexpr std::uint64_t kSize = 256 * 1024;
        const nvrhi::BufferHandle buffer = CreateBuffer(device, kSize);
        Bytes expected = Pattern(kSize, 2);
        REQUIRE(uploader.UploadBuffer(*buffer, expected));
        REQUIRE(uploader.Submit());
        const Bytes small = Pattern(12, 3);
        const Bytes large = Pattern(100000, 4);
        REQUIRE(uploader.UploadBuffer(*buffer, small, 16));
        REQUIRE(uploader.UploadBuffer(*buffer, large, 1024));
        REQUIRE(uploader.Submit());
        std::copy(small.begin(), small.end(), expected.begin() + 16);
        std::copy(large.begin(), large.end(), expected.begin() + 1024);
        CHECK(ReadBuffer(device, *buffer) == expected);
        CHECK(ReadBuffer(device, *buffer, nvrhi::BufferRange(13, 1001)) ==
              Bytes(expected.begin() + 13, expected.begin() + 13 + 1001));
        CHECK(ReadBuffer(device, *buffer, nvrhi::BufferRange(kSize - 3, ~0ull)) ==
              Bytes(expected.end() - 3, expected.end()));
    });
}

TEST_CASE("Resources: invalid uploads and reads are rejected")
{
    RunValidated([](Device& device) {
        ResourceUploader uploader(device);
        const nvrhi::BufferHandle buffer = CreateBuffer(device, 64);
        const nvrhi::BufferHandle common = CreateBuffer(device, 64, nvrhi::ResourceStates::Common);
        const Bytes data = Pattern(64, 1);
        const std::span<const std::byte> bytes(data);
        CHECK_FALSE(uploader.UploadBuffer(*buffer, bytes.first(3)));
        CHECK_FALSE(uploader.UploadBuffer(*buffer, bytes.first(4), 2));
        CHECK_FALSE(uploader.UploadBuffer(*buffer, bytes, 4));
        CHECK_FALSE(uploader.UploadBuffer(*buffer, bytes.first(4), 68));
        CHECK_FALSE(uploader.UploadBuffer(*common, bytes));
        CHECK(uploader.UploadBuffer(*common, {}));

        const nvrhi::TextureDesc desc = TextureDescOf(nvrhi::Format::RGBA8_UNORM, 4, 4);
        nvrhi::TextureDesc commonDesc = desc;
        commonDesc.initialState = nvrhi::ResourceStates::Common;
        const nvrhi::TextureHandle texture = device.GetNvrhi().createTexture(desc);
        const nvrhi::TextureHandle commonTexture = device.GetNvrhi().createTexture(commonDesc);
        TextureSubresourceData texels;
        texels.texels = bytes;
        CHECK_FALSE(uploader.UploadTexture(*commonTexture, texels));
        texels.mipLevel = 1;
        CHECK_FALSE(uploader.UploadTexture(*texture, texels));
        texels.mipLevel = 0;
        texels.arraySlice = 1;
        CHECK_FALSE(uploader.UploadTexture(*texture, texels));
        texels.arraySlice = 0;
        texels.texels = bytes.first(63);
        CHECK_FALSE(uploader.UploadTexture(*texture, texels));
        texels.texels = bytes;
        texels.rowPitch = 15;
        CHECK_FALSE(uploader.UploadTexture(*texture, texels));
        texels.rowPitch = 20;
        CHECK_FALSE(uploader.UploadTexture(*texture, texels));
        CHECK(uploader.GetPendingBytes() == 0);

        BufferReadback bufferReadback(device);
        TextureReadback textureReadback(device);
        const nvrhi::TextureHandle blocks = device.GetNvrhi().createTexture(
            TextureDescOf(nvrhi::Format::BC7_UNORM, 8, 8));
        const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
        commands->open();
        CHECK_FALSE(bufferReadback.Record(*commands, *buffer, nvrhi::BufferRange(64, 4)));
        CHECK_FALSE(bufferReadback.Record(*commands, *buffer, nvrhi::BufferRange(0, 0)));
        CHECK_FALSE(bufferReadback.Record(*commands, *buffer, nvrhi::BufferRange(60, 8)));
        CHECK_FALSE(textureReadback.Record(*commands, *texture, Subresource(1, 0)));
        CHECK_FALSE(textureReadback.Record(*commands, *texture, nvrhi::TextureSlice().setWidth(5)));
        CHECK_FALSE(textureReadback.Record(*commands, *blocks, nvrhi::TextureSlice().setWidth(2)));
        nvrhi::TextureSlice misaligned = nvrhi::TextureSlice().setWidth(4).setHeight(4);
        misaligned.x = 2;
        CHECK_FALSE(textureReadback.Record(*commands, *blocks, misaligned));
        Execute(device, *commands);
        Bytes destination(64);
        CHECK_FALSE(bufferReadback.Read(destination));
        CHECK_FALSE(textureReadback.Read(destination));
    });
}

TEST_CASE("Resources: texture uploads are read back")
{
    RunValidated([](Device& device) {
        {
            INFO("RGBA8 with mips and array");
            nvrhi::TextureDesc desc = TextureDescOf(nvrhi::Format::RGBA8_UNORM, 20, 12);
            desc.dimension = nvrhi::TextureDimension::Texture2DArray;
            desc.arraySize = 3;
            desc.mipLevels = 5;
            CheckRoundTrip(device, desc);
        }
        {
            INFO("Cube");
            nvrhi::TextureDesc desc = TextureDescOf(nvrhi::Format::R8_UNORM, 9, 9);
            desc.dimension = nvrhi::TextureDimension::TextureCube;
            desc.arraySize = 6;
            desc.mipLevels = 2;
            CheckRoundTrip(device, desc);
        }
        {
            INFO("3D");
            nvrhi::TextureDesc desc = TextureDescOf(nvrhi::Format::RGBA16_FLOAT, 8, 6);
            desc.dimension = nvrhi::TextureDimension::Texture3D;
            desc.depth = 5;
            desc.mipLevels = 3;
            CheckRoundTrip(device, desc);
        }
        {
            INFO("BC7 with mips smaller than a block");
            nvrhi::TextureDesc desc = TextureDescOf(nvrhi::Format::BC7_UNORM, 12, 12);
            desc.mipLevels = 4;
            CheckRoundTrip(device, desc);
        }
    });
}

TEST_CASE("Resources: padded pitches and regions")
{
    RunValidated([](Device& device) {
        nvrhi::TextureDesc desc = TextureDescOf(nvrhi::Format::RGBA8_UNORM, 7, 5);
        desc.dimension = nvrhi::TextureDimension::Texture3D;
        desc.depth = 2;
        const nvrhi::TextureHandle texture = device.GetNvrhi().createTexture(desc);

        constexpr std::size_t kRowBytes = 28;
        constexpr std::size_t kRowPitch = 40;
        constexpr std::size_t kSlicePitch = 256;
        const Bytes padded = Pattern(kSlicePitch + 4 * kRowPitch + kRowBytes, 5);
        TextureSubresourceData data;
        data.texels = padded;
        data.rowPitch = kRowPitch;
        data.slicePitch = kSlicePitch;
        ResourceUploader uploader(device);
        REQUIRE(uploader.UploadTexture(*texture, data));
        CHECK(uploader.GetPendingBytes() == 2 * 5 * kRowBytes);
        REQUIRE(uploader.Submit());

        const auto texel = [&](std::size_t x, std::size_t y, std::size_t z,
                               std::size_t count = 1) {
            const std::byte* start = padded.data() + z * kSlicePitch + y * kRowPitch + x * 4;
            return Bytes(start, start + count * 4);
        };
        for (std::uint32_t z = 0; z < 2; ++z)
        {
            const Bytes slice = ReadTexture(device, *texture, Subresource(0, 0, z));
            REQUIRE(slice.size() == 5 * kRowBytes);
            for (std::size_t y = 0; y < 5; ++y)
            {
                CHECK(std::memcmp(slice.data() + y * kRowBytes, texel(0, y, z, 7).data(), kRowBytes) == 0);
            }
        }

        nvrhi::TextureSlice one = Subresource(0, 0, 1).setWidth(1).setHeight(1);
        one.x = 6;
        one.y = 4;
        CHECK(ReadTexture(device, *texture, one) == texel(6, 4, 1));

        nvrhi::TextureSlice region = Subresource(0, 0).setWidth(3).setHeight(2);
        region.x = 2;
        region.y = 1;
        const Bytes part = ReadTexture(device, *texture, region);
        REQUIRE(part.size() == 24);
        CHECK(std::memcmp(part.data(), texel(2, 1, 0, 3).data(), 12) == 0);
        CHECK(std::memcmp(part.data() + 12, texel(2, 2, 0, 3).data(), 12) == 0);
    });
}

TEST_CASE("Resources: readbacks can be reused, reset and destroyed while pending")
{
    RunValidated([](Device& device) {
        constexpr std::uint64_t kSize = 1 << 20;
        const nvrhi::BufferHandle buffer = CreateBuffer(device, kSize);
        const nvrhi::TextureHandle texture =
            device.GetNvrhi().createTexture(TextureDescOf(nvrhi::Format::RGBA8_UNORM, 64, 64));
        const Bytes data = Pattern(kSize, 6);
        const Bytes texels = Pattern(64 * 64 * 4, 7);
        ResourceUploader uploader(device);
        REQUIRE(uploader.UploadBuffer(*buffer, data));
        TextureSubresourceData textureData;
        textureData.texels = texels;
        REQUIRE(uploader.UploadTexture(*texture, textureData));
        REQUIRE(uploader.Submit());

        BufferReadback bufferReadback(device);
        TextureReadback textureReadback(device);
        const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
        Bytes bytes(kSize);
        for (int iteration = 0; iteration < 3; ++iteration)
        {
            commands->open();
            REQUIRE(bufferReadback.Record(*commands, *buffer));
            REQUIRE(textureReadback.Record(*commands, *texture));
            CHECK_FALSE(bufferReadback.IsReady());
            CHECK_FALSE(textureReadback.IsReady());
            Execute(device, *commands);
            bufferReadback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
            textureReadback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
            // Without WaitIdle, as in a frame loop.
            while (!bufferReadback.IsReady() || !textureReadback.IsReady())
            {
                std::this_thread::yield();
            }
            REQUIRE(bufferReadback.Read(bytes));
            CHECK(bytes == data);
            REQUIRE(textureReadback.Read(bytes));
            CHECK(std::equal(texels.begin(), texels.end(), bytes.begin()));
        }

        // Reset before executing: the list may still run, on the abandoned destinations.
        commands->open();
        REQUIRE(bufferReadback.Record(*commands, *buffer));
        REQUIRE(textureReadback.Record(*commands, *texture));
        CHECK_FALSE(bufferReadback.Record(*commands, *buffer));
        CHECK_FALSE(textureReadback.Record(*commands, *texture));
        bufferReadback.Reset();
        textureReadback.Reset();
        CHECK_FALSE(bufferReadback.IsReady());
        REQUIRE(bufferReadback.Record(*commands, *buffer));
        REQUIRE(textureReadback.Record(*commands, *texture));
        Execute(device, *commands);
        bufferReadback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        textureReadback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        REQUIRE(device.WaitIdle());
        CHECK(bufferReadback.IsReady());
        REQUIRE(bufferReadback.Read(bytes));
        CHECK(bytes == data);

        {
            BufferReadback temporary(device);
            TextureReadback temporaryTexture(device);
            commands->open();
            REQUIRE(temporary.Record(*commands, *buffer));
            REQUIRE(temporaryTexture.Record(*commands, *texture));
            Execute(device, *commands);
            temporary.MarkSubmitted(nvrhi::CommandQueue::Graphics);
            temporaryTexture.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        }
        CHECK(device.WaitIdle());
        device.GetNvrhi().runGarbageCollection();
    });
}

TEST_CASE("Resources: a readback is ready as soon as WaitIdle returns")
{
    RunValidated([](Device& device) {
        const nvrhi::BufferHandle buffer = CreateBuffer(device, 4 << 20);
        ResourceUploader uploader(device);
        REQUIRE(uploader.UploadBuffer(*buffer, Pattern(4 << 20, 1)));
        REQUIRE(uploader.Submit());
        BufferReadback readback(device);
        const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
        // The semaphore of a submission may lag behind the idle device: repeat to catch it.
        for (int iteration = 0; iteration < 100; ++iteration)
        {
            commands->open();
            REQUIRE(readback.Record(*commands, *buffer));
            Execute(device, *commands);
            readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
            REQUIRE(device.WaitIdle());
            REQUIRE(readback.IsReady());
        }
    });
}

TEST_CASE("Resources: the uploader submits on destruction and can release its memory")
{
    RunValidated([](Device& device) {
        constexpr std::uint64_t kSize = 1 << 20;
        const nvrhi::BufferHandle buffer = CreateBuffer(device, kSize);
        const nvrhi::BufferHandle other = CreateBuffer(device, kSize);
        {
            ResourceUploader uploader(device);
            REQUIRE(uploader.UploadBuffer(*buffer, Pattern(kSize, 8)));
        }
        CHECK(ReadBuffer(device, *buffer) == Pattern(kSize, 8));

        const ScopedCVar chunkSize("r.Upload.ChunkSize", std::int32_t{64});
        const ScopedCVar retained("r.Upload.MaxRetainedMemory", std::int32_t{0});
        ResourceUploader uploader(device);
        CHECK(uploader.Submit());
        for (std::uint32_t seed = 9; seed < 12; ++seed)
        {
            REQUIRE(uploader.UploadBuffer(*buffer, Pattern(kSize, seed)));
            REQUIRE(uploader.UploadBuffer(*other, Pattern(kSize, seed + 10)));
            REQUIRE(uploader.Submit());
            CHECK(ReadBuffer(device, *buffer) == Pattern(kSize, seed));
            CHECK(ReadBuffer(device, *other) == Pattern(kSize, seed + 10));
            device.GetNvrhi().runGarbageCollection();
        }
    });
}

TEST_CASE("Resources: a buffer is copied on the GPU, also with writes of its source pending")
{
    RunValidated([](Device& device) {
        ResourceUploader uploader(device);
        constexpr std::uint64_t kSize = 256 * 1024;
        const nvrhi::BufferHandle source = CreateBuffer(device, kSize);
        const Bytes data = Pattern(kSize, 5);

        // Written and copied twice in one submission: a small write, which goes another way, and a large one.
        const nvrhi::BufferHandle first = CreateBuffer(device, 2 * kSize, nvrhi::ResourceStates::UnorderedAccess);
        const nvrhi::BufferHandle second = CreateBuffer(device, kSize);
        const Bytes tail = Pattern(16, 6);
        Bytes expected = data;
        std::copy(tail.begin(), tail.end(), expected.end() - 16);
        REQUIRE(uploader.UploadBuffer(*source, std::span(data).first(kSize - 16)));
        REQUIRE(uploader.UploadBuffer(*source, tail, kSize - 16));
        CHECK(uploader.CopyBuffer(*first, *source, kSize));
        CHECK(uploader.CopyBuffer(*second, *first, 1024));
        // Past the copied bytes.
        REQUIRE(uploader.UploadBuffer(*first, data, kSize));
        CHECK(uploader.GetPendingBytes() == 2 * kSize);
        REQUIRE(uploader.Submit());

        const Bytes read = ReadBuffer(device, *first);
        CHECK(Bytes(read.begin(), read.begin() + kSize) == expected);
        CHECK(Bytes(read.begin() + kSize, read.end()) == data);
        CHECK(ReadBuffer(device, *second, nvrhi::BufferRange(0, 1024)) == Bytes(data.begin(), data.begin() + 1024));

        // Alone in its submission, with nothing staged: how a buffer grows.
        const nvrhi::BufferHandle grown = CreateBuffer(device, 2 * kSize);
        CHECK(uploader.CopyBuffer(*grown, *first, 2 * kSize));
        CHECK(uploader.GetPendingBytes() == 0);
        REQUIRE(uploader.Submit());
        CHECK(ReadBuffer(device, *grown) == read);
    });
}

TEST_CASE("Resources: copies that do not fit or with invalid buffers are rejected")
{
    RunValidated([](Device& device) {
        ResourceUploader uploader(device);
        const nvrhi::BufferHandle large = CreateBuffer(device, 64);
        const nvrhi::BufferHandle small = CreateBuffer(device, 32);
        const nvrhi::BufferHandle untracked =
            device.GetNvrhi().createBuffer(nvrhi::BufferDesc().setByteSize(64).setDebugName("Untracked"));
        const nvrhi::BufferHandle volatileBuffer = device.GetNvrhi().createBuffer(
            nvrhi::utils::CreateVolatileConstantBufferDesc(64, "Volatile", 4));
        const nvrhi::BufferHandle onCpu = device.GetNvrhi().createBuffer(
            nvrhi::BufferDesc()
                .setByteSize(64)
                .setCpuAccess(nvrhi::CpuAccessMode::Read)
                .setDebugName("On the CPU")
                .enableAutomaticStateTracking(nvrhi::ResourceStates::CopyDest));

        CHECK_FALSE(uploader.CopyBuffer(*large, *large, 4));
        CHECK_FALSE(uploader.CopyBuffer(*small, *large, 36));
        CHECK_FALSE(uploader.CopyBuffer(*large, *small, 36));
        CHECK_FALSE(uploader.CopyBuffer(*large, *small, 6));
        for (nvrhi::IBuffer* invalid : {untracked.Get(), volatileBuffer.Get(), onCpu.Get()})
        {
            REQUIRE(invalid != nullptr);
            CHECK_FALSE(uploader.CopyBuffer(*large, *invalid, 4));
            CHECK_FALSE(uploader.CopyBuffer(*invalid, *large, 4));
        }
        CHECK(uploader.CopyBuffer(*large, *small, 0));
        CHECK(uploader.CopyBuffer(*large, *small, 32));
        CHECK(uploader.Submit());
    });
}
