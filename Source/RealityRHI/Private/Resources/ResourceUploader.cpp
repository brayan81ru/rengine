#include <RealityRHI/Resources/ResourceUploader.h>

#include "RhiLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/TextureSubresourceData.h>
#include <RealityRHI/Resources/TextureSubresourceLayout.h>

#include <algorithm>
#include <bit>
#include <exception>

namespace reality::rhi
{

namespace
{

core::CVar<std::int32_t> CVarUploadChunkSize("r.Upload.ChunkSize", 4096,
                                             "KiB of each staging buffer of the uploads, at least 64.");
core::CVar<std::int32_t> CVarUploadMaxRetainedMemory(
    "r.Upload.MaxRetainedMemory", 64, "MiB of staging memory kept for the next uploads.");

template <typename Desc>
bool HasUploadState(const Desc& desc) noexcept
{
    return desc.keepInitialState && desc.initialState != nvrhi::ResourceStates::Common &&
           desc.initialState != nvrhi::ResourceStates::Unknown;
}

// What a buffer needs so that a ResourceUploader writes or copies it.
bool IsUploadBuffer(const nvrhi::BufferDesc& desc) noexcept
{
    return !desc.isVolatile && desc.cpuAccess == nvrhi::CpuAccessMode::None && HasUploadState(desc);
}

} // namespace

ResourceUploader::ResourceUploader(Device& device)
    : m_device(device)
{
}

ResourceUploader::~ResourceUploader()
{
    Submit();
}

bool ResourceUploader::UploadBuffer(nvrhi::IBuffer& buffer, std::span<const std::byte> data,
                                    std::uint64_t offset)
{
    if (data.empty())
    {
        return true;
    }

    const nvrhi::BufferDesc& desc = buffer.getDesc();
    const bool isInRange = offset <= desc.byteSize && data.size() <= desc.byteSize - offset;
    if (offset % 4 != 0 || data.size() % 4 != 0 || !isInRange || !IsUploadBuffer(desc))
    {
        REALITY_LOG(LogRHI, Error,
                    "Cannot upload {} bytes at {} to buffer '{}' of {} bytes: offset and size must be "
                    "multiples of 4 inside it, and it needs state tracking with a state other than Common, "
                    "no CPU access and not be volatile",
                    data.size(), offset, desc.debugName, desc.byteSize);
        return false;
    }

    try
    {
        if (!EnsureOpen())
        {
            return false;
        }
        m_commandList->writeBuffer(&buffer, data.data(), data.size(), offset);
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Uploading to buffer '{}' failed: {}", desc.debugName, error.what());
        return false;
    }
    m_pendingBytes += data.size();
    return true;
}

bool ResourceUploader::UploadTexture(nvrhi::ITexture& texture, const TextureSubresourceData& data)
{
    const nvrhi::TextureDesc& desc = texture.getDesc();
    const nvrhi::FormatInfo& info = nvrhi::getFormatInfo(desc.format);
    const TextureSubresourceLayout layout = TextureSubresourceLayout::ComputeMip(desc, data.mipLevel);
    const std::uint32_t sliceLimit =
        desc.dimension == nvrhi::TextureDimension::Texture3D ? 1u : desc.arraySize;
    if (layout.GetByteSize() == 0 || data.arraySlice >= sliceLimit || desc.sampleCount != 1 ||
        info.hasDepth || info.hasStencil || !std::has_single_bit(std::uint32_t{info.bytesPerBlock}) ||
        !HasUploadState(desc))
    {
        REALITY_LOG(LogRHI, Error,
                    "Cannot upload mip {} slice {} of texture '{}': it must exist, and the texture needs "
                    "state tracking with a state other than Common, one sample and a color format with a "
                    "power of two block size",
                    data.mipLevel, data.arraySlice, desc.debugName);
        return false;
    }

    const std::uint64_t size = data.texels.size();
    const std::uint64_t rowPitch = data.rowPitch != 0 ? data.rowPitch : layout.rowBytes;
    const std::uint64_t slicePitch = data.slicePitch != 0 ? data.slicePitch : rowPitch * layout.rowCount;
    // Bounding the pitches first keeps the products below from overflowing.
    bool isEnough = rowPitch >= layout.rowBytes && (layout.rowCount == 1 || rowPitch <= size);
    std::uint64_t sliceBytes = 0;
    if (isEnough)
    {
        sliceBytes = rowPitch * (layout.rowCount - 1) + layout.rowBytes;
        isEnough = layout.sliceCount == 1 ? sliceBytes <= size
                                          : slicePitch >= sliceBytes && slicePitch <= size &&
                                                slicePitch * (layout.sliceCount - 1) + sliceBytes <= size;
    }
    if (!isEnough)
    {
        REALITY_LOG(LogRHI, Error,
                    "Cannot upload to texture '{}': {} bytes are too few, or the pitches {} and {} too small",
                    desc.debugName, size, rowPitch, slicePitch);
        return false;
    }

    try
    {
        if (!EnsureOpen())
        {
            return false;
        }
        m_commandList->writeTexture(&texture, data.arraySlice, data.mipLevel, data.texels.data(),
                                    static_cast<std::size_t>(rowPitch),
                                    static_cast<std::size_t>(slicePitch));
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Uploading to texture '{}' failed: {}", desc.debugName, error.what());
        return false;
    }
    m_pendingBytes += layout.GetByteSize();
    return true;
}

bool ResourceUploader::CopyBuffer(nvrhi::IBuffer& destination, nvrhi::IBuffer& source, std::uint64_t size)
{
    if (size == 0)
    {
        return true;
    }

    const nvrhi::BufferDesc& to = destination.getDesc();
    const nvrhi::BufferDesc& from = source.getDesc();
    if (&destination == &source || size % 4 != 0 || size > to.byteSize || size > from.byteSize ||
        !IsUploadBuffer(to) || !IsUploadBuffer(from))
    {
        REALITY_LOG(LogRHI, Error,
                    "Cannot copy {} bytes from buffer '{}' of {} bytes to buffer '{}' of {} bytes: they must be "
                    "two, the size a multiple of 4 inside both, and both need state tracking with a state other "
                    "than Common, no CPU access and not be volatile",
                    size, from.debugName, from.byteSize, to.debugName, to.byteSize);
        return false;
    }

    try
    {
        if (!EnsureOpen())
        {
            return false;
        }
        // The automatic barriers of NVRHI order it after the writes to the source, also the ones in this list.
        m_commandList->copyBuffer(&destination, 0, &source, 0, size);
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Copying buffer '{}' to '{}' failed: {}", from.debugName, to.debugName,
                    error.what());
        return false;
    }
    return true;
}

bool ResourceUploader::Submit()
{
    if (!m_isOpen)
    {
        return true;
    }
    m_isOpen = false;
    m_pendingBytes = 0;

    try
    {
        m_commandList->close();
        m_device.GetNvrhi().executeCommandList(m_commandList);
        const std::uint64_t maxRetained =
            static_cast<std::uint64_t>(std::max(CVarUploadMaxRetainedMemory.Get(), 0)) * 1024 * 1024;
        if (m_commandList->getInternalMemoryUsage().uploadBytes > maxRetained)
        {
            // NVRHI keeps the list and its memory alive until the GPU finishes.
            m_commandList = nullptr;
        }
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Submitting uploads failed: {}", error.what());
        m_commandList = nullptr;
        return false;
    }
    return true;
}

bool ResourceUploader::EnsureOpen()
{
    if (!m_commandList)
    {
        const auto chunkSize =
            static_cast<std::size_t>(std::max(CVarUploadChunkSize.Get(), 64)) * 1024;
        m_commandList = m_device.GetNvrhi().createCommandList(
            nvrhi::CommandListParameters().setUploadChunkSize(chunkSize));
        if (!m_commandList)
        {
            REALITY_LOG(LogRHI, Error, "Creating the upload command list failed");
            return false;
        }
    }
    if (!m_isOpen)
    {
        m_commandList->open();
        m_isOpen = true;
    }
    return true;
}

} // namespace reality::rhi
