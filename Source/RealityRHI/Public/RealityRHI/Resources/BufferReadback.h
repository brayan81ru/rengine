#pragma once

#include <RealityRHI/Resources/ReadbackTracker.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace reality::rhi
{

class Device;

// Brings the contents of a buffer to the CPU without blocking: the copy is recorded in one frame and
// read some frames later. NVRHI alone would block when mapping, and does not make the copy visible to
// the CPU.
//
//   readback.Record(commandList, buffer);
//   ... close and execute commandList on the graphics queue ...
//   readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
//   ... in later frames ...
//   if (readback.IsReady()) { readback.Read(bytes); }
//
// Holds one copy at a time. To read something every frame, use FramesInFlight::kMaxCount of them.
//
// Ownership: whoever wants the data.
// Lifetime: the Device must outlive it. It may be destroyed at any moment.
// Threads: one at a time. Record on the thread that records the command list; the rest on the thread
// that submits to the Device, see its rules.
class BufferReadback
{
public:
    explicit BufferReadback(Device& device, std::string debugName = "Buffer readback");

    BufferReadback(const BufferReadback&) = delete;
    BufferReadback& operator=(const BufferReadback&) = delete;

    // Records the copy of a range of the source. The list must be open. Its graphics or compute state
    // is cleared, as with ICommandList::clearState, because copies are not allowed in a render pass.
    //
    // With automatic barriers, the list must know the state of the source. Without them, the caller
    // must have committed CopySource.
    //
    // false, with the reason logged and nothing recorded, if the range is empty or not inside the
    // source, the source is volatile, there is no memory, or the previous copy has not finished.
    bool Record(nvrhi::ICommandList& commandList, nvrhi::IBuffer& source,
                nvrhi::BufferRange range = nvrhi::EntireBuffer);

    // Required after executing the command list given to Record (asserted).
    void MarkSubmitted(nvrhi::CommandQueue queue) { m_tracker.MarkSubmitted(queue); }

    // Whether Read can be called. Never blocks.
    bool IsReady() const { return m_tracker.IsReady(); }

    // Bytes of the last recorded copy.
    std::uint64_t GetByteSize() const noexcept { return m_byteSize; }

    // Copies the data, at the start of destination. It can be repeated until the next Record.
    //
    // false, with the reason logged and nothing copied, if it is not ready or destination is smaller
    // than GetByteSize.
    bool Read(std::span<std::byte> destination);

    // Abandons the current copy, if any. Required if its command list will not be executed.
    void Reset();

private:
    Device& m_device;
    std::string m_debugName;
    ReadbackTracker m_tracker;
    nvrhi::BufferHandle m_buffer; // CPU readable. Reused while the copies fit.
    std::uint64_t m_byteSize = 0;
};

} // namespace reality::rhi
