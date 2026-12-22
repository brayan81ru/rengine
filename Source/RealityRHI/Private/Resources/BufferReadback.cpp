#include <RealityRHI/Resources/BufferReadback.h>

#include "HostReadBarrier.h"
#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>

#include <cstring>
#include <exception>
#include <utility>

namespace reality::rhi
{

BufferReadback::BufferReadback(Device& device, std::string debugName)
    : m_device(device)
    , m_debugName(std::move(debugName))
    , m_tracker(device)
{
}

bool BufferReadback::Record(nvrhi::ICommandList& commandList, nvrhi::IBuffer& source,
                            nvrhi::BufferRange range)
{
    const nvrhi::BufferDesc& sourceDesc = source.getDesc();
    // Not BufferRange::resolve: it clamps what does not fit instead of rejecting it.
    const std::uint64_t available =
        range.byteOffset < sourceDesc.byteSize ? sourceDesc.byteSize - range.byteOffset : 0;
    const std::uint64_t size =
        range.byteSize == nvrhi::EntireBuffer.byteSize ? available : range.byteSize;
    if (size == 0 || size > available || sourceDesc.isVolatile)
    {
        REALITY_LOG(LogRHI, Error,
                    "{}: cannot read {} bytes at {} of buffer '{}' of {} bytes (volatile buffers cannot be "
                    "read)",
                    m_debugName, range.byteSize, range.byteOffset, sourceDesc.debugName, sourceDesc.byteSize);
        return false;
    }
    if (!m_tracker.CanRecord())
    {
        REALITY_LOG(LogRHI, Error, "{}: the previous copy has not finished", m_debugName);
        return false;
    }

    try
    {
        if (!m_buffer || m_buffer->getDesc().byteSize < size)
        {
            m_buffer = m_device.GetNvrhi().createBuffer(
                nvrhi::BufferDesc()
                    .setByteSize(size)
                    .setCpuAccess(nvrhi::CpuAccessMode::Read)
                    .setDebugName(m_debugName)
                    .enableAutomaticStateTracking(nvrhi::ResourceStates::CopyDest));
        }
        if (!m_buffer)
        {
            REALITY_LOG(LogRHI, Error, "{}: no memory for {} bytes", m_debugName, size);
            return false;
        }

        commandList.clearState();
        commandList.copyBuffer(m_buffer, 0, &source, range.byteOffset, size);
        HostReadBarrier::Record(commandList);
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "{}: recording the copy failed: {}", m_debugName, error.what());
        return false;
    }

    m_byteSize = size;
    m_tracker.MarkRecorded();
    return true;
}

bool BufferReadback::Read(std::span<std::byte> destination)
{
    if (!m_tracker.IsReady() || destination.size() < m_byteSize)
    {
        REALITY_LOG(LogRHI, Error, "{}: not ready, or {} bytes are too few for {}", m_debugName,
                    destination.size(), m_byteSize);
        return false;
    }
    try
    {
        nvrhi::IDevice& device = m_device.GetNvrhi();
        const void* mapped = device.mapBuffer(m_buffer, nvrhi::CpuAccessMode::Read);
        if (!mapped)
        {
            REALITY_LOG(LogRHI, Error, "{}: mapping failed", m_debugName);
            return false;
        }
        std::memcpy(destination.data(), mapped, static_cast<std::size_t>(m_byteSize));
        device.unmapBuffer(m_buffer);
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "{}: reading failed: {}", m_debugName, error.what());
        return false;
    }
    return true;
}

void BufferReadback::Reset()
{
    // The GPU may still write to it, now or when the list is executed. NVRHI keeps it alive for that.
    if (!m_tracker.CanRecord())
    {
        m_buffer = nullptr;
    }
    m_tracker.Reset();
}

} // namespace reality::rhi
