#pragma once

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderCore/RenderThread/RenderFrame.h>

#include <array>
#include <concepts>
#include <cstdint>

namespace reality::rendercore
{

// The render proxies of one kind, or anything else that the Game Thread copies for the Render Thread in every
// frame: one copy for each slot, so that one thread writes a frame while the other one reads the previous.
//
// T has values and nothing that leads back to the game: no pointers to components nor entities. Normally it has
// vectors that are cleared and filled again, which after the first frames allocate nothing.
//
// The memory is always the one of kMaxSlots copies; those that r.RenderThread.BufferCount leaves out stay as
// they are.
//
// Ownership: whoever has the RenderThread, or the system that fills it.
// Lifetime: it must outlive every frame that reads it. Declare it before the RenderThread, or call Flush first.
// Threads: Write on the Game Thread, Read on the Render Thread. There are no locks: RenderThread orders both.
template <std::default_initializable T>
class ProxyBuffer
{
public:
    ProxyBuffer() = default;

    ProxyBuffer(const ProxyBuffer&) = delete;
    ProxyBuffer& operator=(const ProxyBuffer&) = delete;

    // Between BeginFrame, which gives the frame, and EndFrame. It still has what an older frame wrote: replace
    // all of it. It may be called several times in a frame, for the same object.
    T& Write(const RenderFrame& frame) noexcept
    {
        REALITY_ASSERT(frame.number != 0 && frame.slot < RenderFrame::kMaxSlots);
        Slot& slot = m_slots[frame.slot];
        slot.frameNumber = frame.number;
        return slot.value;
    }

    // Inside the function given to EndFrame for that frame. Do not keep the reference afterwards. The frame must
    // have been written (asserted).
    const T& Read(const RenderFrame& frame) const noexcept
    {
        REALITY_ASSERT(frame.number != 0 && frame.slot < RenderFrame::kMaxSlots);
        const Slot& slot = m_slots[frame.slot];
        REALITY_ASSERT(slot.frameNumber == frame.number);
        return slot.value;
    }

private:
    struct Slot
    {
        std::uint64_t frameNumber = 0; // The last one that wrote it.
        T value{};
    };

    std::array<Slot, RenderFrame::kMaxSlots> m_slots;
};

} // namespace reality::rendercore
