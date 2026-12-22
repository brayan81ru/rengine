#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{

// A transient texture. Unlike nvrhi::TextureDesc it has no string, so copying it allocates nothing, and no
// usage flags: the graph deduces them from the declared accesses.
struct RdgTextureDesc
{
    std::uint32_t width = 1;
    std::uint32_t height = 1;
    std::uint32_t depth = 1;
    std::uint32_t arraySize = 1;
    std::uint32_t mipLevels = 1;
    std::uint32_t sampleCount = 1;
    nvrhi::Format format = nvrhi::Format::UNKNOWN; // Required.
    nvrhi::TextureDimension dimension = nvrhi::TextureDimension::Texture2D;
    bool isTypeless = false; // To view it with other formats of the same family.

    bool operator==(const RdgTextureDesc&) const = default;
};

} // namespace reality::rendercore
