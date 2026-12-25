#pragma once

#include <cstdint>
#include <string>

namespace reality::cooker
{

// A file whose bytes decide an output: the source, a .mtl... Not the .rmeta nor Assets.rcook: their resolved settings are
// in CookCacheRecord, so that a change that does not reach an asset does not cook it again.
struct CookInput
{
    std::string path; // Relative to the root of the sources.
    std::uint64_t size = 0;
    std::uint64_t contentHash = 0; // core::Fnv1a64 of the file.

    friend bool operator==(const CookInput&, const CookInput&) = default;
};

} // namespace reality::cooker
