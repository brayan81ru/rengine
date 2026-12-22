#pragma once

#include <nvrhi/nvrhi.h>

namespace reality::rendercore
{

// The physical resource given to a TransientRequest. Only the one of its type is not null.
struct TransientResource
{
    nvrhi::TextureHandle texture;
    nvrhi::BufferHandle buffer;

    // Another request of the same graph, with an earlier lifetime, used some of its memory: the first group
    // that uses it needs a rhi::FullBarrier.
    bool isReusingMemory = false;
};

} // namespace reality::rendercore
