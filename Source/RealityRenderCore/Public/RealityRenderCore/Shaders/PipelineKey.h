#pragma once

#include <compare>
#include <cstdint>

namespace reality::rendercore
{

// Identity of a pipeline that is the same in every run: a Fnv1a64 of all that decides what the driver compiles, described
// by value and never by address. See PipelineKeyBuilder.
//
// It tells what this computer has already compiled (rhi::PipelineCacheFile keeps the keys with the data of the driver).
// It is not a guarantee: the driver decides by itself what it reuses. A collision, or a key that lies, only makes the
// progress of the start wrong, never the image.
struct PipelineKey
{
    // Raise it when the bytes that PipelineKeyBuilder hashes change, also if NVRHI renumbers an enum. Then every pipeline
    // counts as new once; the data of the driver stays valid.
    static constexpr std::uint32_t kVersion = 1;

    std::uint64_t value = 0; // 0: none.

    auto operator<=>(const PipelineKey&) const = default;
};

static_assert(sizeof(PipelineKey) == 8);

} // namespace reality::rendercore
