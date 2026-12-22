#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{

// A transient buffer in GPU memory. The graph deduces the rest of nvrhi::BufferDesc from the declared
// accesses. Volatile, upload and readback buffers are neither transient nor declared: they have no states.
struct RdgBufferDesc
{
    std::uint64_t byteSize = 0; // Required.
    std::uint32_t structStride = 0; // Not zero for structured views.
    nvrhi::Format format = nvrhi::Format::UNKNOWN; // Not UNKNOWN for typed views.
    bool hasRawViews = false; // For ByteAddressBuffer views.

    bool operator==(const RdgBufferDesc&) const = default;
};

} // namespace reality::rendercore
