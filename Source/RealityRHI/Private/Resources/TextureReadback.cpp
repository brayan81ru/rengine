#include <RealityRHI/Resources/TextureReadback.h>

#include "HostReadBarrier.h"
#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <exception>
#include <utility>

namespace reality::rhi
{

namespace
{

// Resolves the default sizes of the region and checks it against the texture and its block size.
bool ResolveRegion(const nvrhi::TextureDesc& desc, nvrhi::TextureSlice& region) noexcept
{
    const bool is3D = desc.dimension == nvrhi::TextureDimension::Texture3D;
    // TextureSlice::resolve requires an existing level.
    if (desc.sampleCount != 1 || region.mipLevel >= desc.mipLevels ||
        region.arraySlice >= (is3D ? 1u : desc.arraySize))
    {
        return false;
    }
    const nvrhi::FormatInfo& info = nvrhi::getFormatInfo(desc.format);
    if (info.hasDepth && info.hasStencil)
    {
        return false;
    }

    const std::uint32_t mipWidth = std::max(desc.width >> region.mipLevel, 1u);
    const std::uint32_t mipHeight = std::max(desc.height >> region.mipLevel, 1u);
    const std::uint32_t mipDepth = is3D ? std::max(desc.depth >> region.mipLevel, 1u) : 1u;
    region = region.resolve(desc);

    const auto fits = [](std::uint32_t offset, std::uint32_t size, std::uint32_t limit) {
        return size != 0 && offset < limit && size <= limit - offset;
    };
    const auto coversBlocks = [&info](std::uint32_t offset, std::uint32_t size, std::uint32_t limit) {
        return offset % info.blockSize == 0 && (size % info.blockSize == 0 || offset + size == limit);
    };
    return region.depth == 1 && fits(region.x, region.width, mipWidth) &&
           fits(region.y, region.height, mipHeight) && region.z < mipDepth &&
           coversBlocks(region.x, region.width, mipWidth) && coversBlocks(region.y, region.height, mipHeight);
}

} // namespace

TextureReadback::TextureReadback(Device& device, std::string debugName)
    : m_device(device)
    , m_debugName(std::move(debugName))
    , m_tracker(device)
{
}

bool TextureReadback::Record(nvrhi::ICommandList& commandList, nvrhi::ITexture& source,
                             const nvrhi::TextureSlice& region)
{
    const nvrhi::TextureDesc& sourceDesc = source.getDesc();
    nvrhi::TextureSlice resolved = region;
    if (!ResolveRegion(sourceDesc, resolved))
    {
        REALITY_LOG(LogRHI, Error, "{}: invalid region or texture '{}'", m_debugName, sourceDesc.debugName);
        return false;
    }
    if (!m_tracker.CanRecord())
    {
        REALITY_LOG(LogRHI, Error, "{}: the previous copy has not finished", m_debugName);
        return false;
    }

    const TextureSubresourceLayout layout =
        TextureSubresourceLayout::Compute(sourceDesc.format, resolved.width, resolved.height, 1);
    // NVRHI uses the width of the staging texture as the row length, which must be whole blocks.
    const nvrhi::FormatInfo& info = nvrhi::getFormatInfo(sourceDesc.format);
    const auto width = static_cast<std::uint32_t>(layout.rowBytes / info.bytesPerBlock) * info.blockSize;
    const std::uint32_t height = layout.rowCount * info.blockSize;

    try
    {
        if (!m_texture || m_texture->getDesc().width != width || m_texture->getDesc().height != height ||
            m_texture->getDesc().format != sourceDesc.format)
        {
            nvrhi::TextureDesc desc;
            desc.width = width;
            desc.height = height;
            desc.format = sourceDesc.format;
            desc.debugName = m_debugName;
            m_texture = m_device.GetNvrhi().createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
        }
        if (!m_texture)
        {
            REALITY_LOG(LogRHI, Error, "{}: no memory for {} bytes", m_debugName, layout.GetByteSize());
            return false;
        }

        commandList.clearState();
        commandList.copyTexture(m_texture, nvrhi::TextureSlice(), &source, resolved);
        HostReadBarrier::Record(commandList);
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "{}: recording the copy failed: {}", m_debugName, error.what());
        return false;
    }

    m_layout = layout;
    m_tracker.MarkRecorded();
    return true;
}

bool TextureReadback::Read(std::span<std::byte> destination)
{
    if (!m_tracker.IsReady() || destination.size() < m_layout.GetByteSize())
    {
        REALITY_LOG(LogRHI, Error, "{}: not ready, or {} bytes are too few for {}", m_debugName,
                    destination.size(), m_layout.GetByteSize());
        return false;
    }
    try
    {
        nvrhi::IDevice& device = m_device.GetNvrhi();
        std::size_t rowPitch = 0;
        const auto* mapped = static_cast<const std::byte*>(device.mapStagingTexture(
            m_texture, nvrhi::TextureSlice(), nvrhi::CpuAccessMode::Read, &rowPitch));
        if (!mapped)
        {
            REALITY_LOG(LogRHI, Error, "{}: mapping failed", m_debugName);
            return false;
        }
        const auto rowBytes = static_cast<std::size_t>(m_layout.rowBytes);
        for (std::uint32_t row = 0; row < m_layout.rowCount; ++row)
        {
            std::memcpy(destination.data() + row * rowBytes, mapped + row * rowPitch, rowBytes);
        }
        device.unmapStagingTexture(m_texture);
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "{}: reading failed: {}", m_debugName, error.what());
        return false;
    }
    return true;
}

void TextureReadback::Reset()
{
    // The GPU may still write to it, now or when the list is executed. NVRHI keeps it alive for that.
    if (!m_tracker.CanRecord())
    {
        m_texture = nullptr;
    }
    m_tracker.Reset();
}

} // namespace reality::rhi
