#pragma once

namespace nvrhi
{
class ICommandList;
}

namespace reality::rhi
{

// Makes the copies recorded so far visible to the CPU once the GPU finishes them. Waiting for the
// semaphore of the submission is not enough: Vulkan also asks for a memory dependency with the host
// stage, and NVRHI records none.
class HostReadBarrier
{
public:
    // The list must be open and outside of a render pass.
    static void Record(nvrhi::ICommandList& commandList);
};

} // namespace reality::rhi
