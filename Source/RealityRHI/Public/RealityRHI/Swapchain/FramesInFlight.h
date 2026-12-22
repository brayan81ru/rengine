#pragma once

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace reality::rhi
{

class Device;

// Limits how many frames the CPU prepares ahead of the GPU, and tells which per frame resources are
// free. Independent of windows: one object for the whole Device, also without a swapchain.
//
// CVar r.FramesInFlight, read by every Begin: frames the GPU may have pending while the CPU prepares
// one, counting that one. Clamped to [1, kMaxCount]; defaults to 2. More gives smoother frame rates,
// less gives lower latency.
//
// Ownership: whoever owns the frame loop.
// Lifetime: the Device must outlive it.
// Threads: always the thread that submits to the Device, see its rules.
class FramesInFlight
{
public:
    // Size for arrays of resources indexed by GetSlot.
    static constexpr std::uint32_t kMaxCount = 3;

    explicit FramesInFlight(Device& device);

    // Does not wait for the GPU.
    ~FramesInFlight();

    FramesInFlight(const FramesInFlight&) = delete;
    FramesInFlight& operator=(const FramesInFlight&) = delete;

    // Starts a frame: blocks until the GPU has finished, on every queue, the last frame that used the
    // same slot, and then lets NVRHI release what is no longer in use. A change of the CVar waits for
    // all the pending frames.
    //
    // false, with the reason logged, if the device was lost: no frame has started.
    bool Begin();

    // Ends the frame: what was submitted until now, on any queue, belongs to it. Required after each
    // successful Begin (asserted), even if the frame submitted nothing. Work submitted between End and
    // Begin belongs to the next frame.
    void End();

    // Counts the frames, starting at 1 with the first Begin; 0 before it. Never repeats.
    std::uint64_t GetFrameNumber() const noexcept { return m_frameNumber; }

    // In [0, kMaxCount). The GPU no longer uses the resources that the last frame with this slot used.
    std::uint32_t GetSlot() const noexcept { return m_slot; }

private:
    static constexpr std::size_t kQueueCount = static_cast<std::size_t>(nvrhi::CommandQueue::Count);

    // One query for each queue the device has; null for the rest.
    struct Slot
    {
        std::array<nvrhi::EventQueryHandle, kQueueCount> queries;
    };

    // Waits for the last frame that used the slot, if any, and resets its queries.
    void WaitForSlot(Slot& slot);

    Device& m_device;
    std::array<Slot, kMaxCount> m_slots;
    std::uint64_t m_frameNumber = 0;
    std::uint32_t m_slot = 0;
    std::uint32_t m_count = 0; // In effect. 0 before the first Begin.
    bool m_isFrameOpen = false;
};

} // namespace reality::rhi
