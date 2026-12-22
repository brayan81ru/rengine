#pragma once

namespace nvrhi
{
class ICommandList;
}

namespace reality::rhi
{

// Makes everything recorded or submitted before it on the same queue finish, and its writes visible to
// everything after it. NVRHI only places barriers when the state of one resource changes, which does not
// cover:
// - Two resources that share memory. The Vulkan specification asks for a memory dependency between them
//   ("Memory Aliasing"), and NVRHI has no aliasing barriers.
// - Two consecutive writes in the same state, except UnorderedAccess: two copies to one buffer, or two
//   render passes that write the same depth texture.
//
// It is a global VkMemoryBarrier2 from ALL_COMMANDS and MEMORY_WRITE to ALL_COMMANDS and MEMORY_READ |
// MEMORY_WRITE. It changes no image layout. It stops the GPU from overlapping work: one for each point of
// the frame that needs it, not one for each resource.
//
// Threads: the one that records the command list.
class FullBarrier
{
public:
    // The list must be open. Ends the current render pass and clears the state cached by NVRHI, with
    // ICommandList::clearState, because Vulkan does not allow it inside of a render pass.
    static void Record(nvrhi::ICommandList& commandList);
};

} // namespace reality::rhi
