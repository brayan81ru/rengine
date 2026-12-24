#pragma once

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace reality::rhi
{
class Device;
}

namespace reality::rendercore
{

// Binding sets for the resources of a graph, which are only known while it is executed. NVRHI makes a descriptor
// pool for each set, so creating them in every frame is slow; transient resources are usually the same from frame
// to frame, see TransientResourcePool, and so are their sets.
//
// Sets are compared by layout and by every field of their items, also arrayElement, which the operators and the
// hash of nvrhi::BindingSetItem ignore.
//
// A set keeps its resources alive. Those not used in some frames are released:
//
// CVar r.BindingSets.RetainedFrames, read by every BeginFrame: frames without use after which a set is released.
// Defaults to 8, at least 1.
//
// Ownership: whoever renders; one is enough.
// Lifetime: the Device must outlive it. Command lists keep the sets they use alive until the GPU finishes.
// Threads: one at a time, the one that records the frame.
class BindingSetCache
{
public:
    explicit BindingSetCache(rhi::Device& device);

    BindingSetCache(const BindingSetCache&) = delete;
    BindingSetCache& operator=(const BindingSetCache&) = delete;

    // The set for this description, created if needed. Valid until the next BeginFrame or Clear. nullptr, with the
    // reason logged, if it could not be created: do not draw. The layout must be a regular one, kept by the caller
    // as long as this object.
    nvrhi::IBindingSet* Get(const nvrhi::BindingSetDesc& desc, nvrhi::IBindingLayout& layout);

    // Once per frame, before the first Get.
    void BeginFrame();

    // Releases everything, such as before destroying an imported texture.
    void Clear() noexcept { m_entries.clear(); }

private:
    struct Entry
    {
        nvrhi::BindingSetDesc desc; // The one given: the validation layer of NVRHI may change that of the set.
        nvrhi::BindingLayoutHandle layout;
        nvrhi::BindingSetHandle set;
        std::uint64_t lastUsedFrame = 0;
    };

    rhi::Device& m_device;
    std::unordered_multimap<std::size_t, Entry> m_entries; // By the hash of the layout and the items: there may be hundreds.
    std::uint64_t m_frame = 0;
};

} // namespace reality::rendercore
