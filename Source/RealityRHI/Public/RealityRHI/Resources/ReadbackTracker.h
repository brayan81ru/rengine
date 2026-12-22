#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rhi
{

class Device;

// Where a copy to CPU memory is on its way through the GPU. Shared by BufferReadback and
// TextureReadback, which are what the rest of the engine uses.
//
// Lifetime: the Device must outlive it.
// Threads: one at a time. MarkSubmitted and IsReady on the thread that submits to the Device.
class ReadbackTracker
{
public:
    explicit ReadbackTracker(Device& device);

    ReadbackTracker(const ReadbackTracker&) = delete;
    ReadbackTracker& operator=(const ReadbackTracker&) = delete;

    // Whether a new copy can be recorded: there is none, or the last one finished.
    bool CanRecord() const;

    // After recording the copy. Requires CanRecord (asserted).
    void MarkRecorded();

    // After executing the command list with the copy, on that queue and before Device::WaitIdle or
    // anything else that expects it to finish. Requires a recorded copy (asserted).
    void MarkSubmitted(nvrhi::CommandQueue queue);

    // Whether the GPU finished the copy. Never blocks. false, with the reason logged, if the device was
    // lost.
    bool IsReady() const;

    // Forgets the copy. If it had not finished, its destination must not be used again.
    void Reset();

private:
    enum class State : std::uint8_t
    {
        Idle,
        Recorded,
        Submitted
    };

    Device& m_device;
    nvrhi::EventQueryHandle m_query;
    State m_state = State::Idle;
};

} // namespace reality::rhi
