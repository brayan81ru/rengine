#pragma once

#include <cstdint>

namespace reality::cooker
{

// Of the code that makes each type of cooked asset, for the key of the cache. Increase one when a change makes the same
// inputs and settings give other bytes: without it, the old result would be reused.
struct CookVersions
{
    static constexpr std::uint32_t kMesh = 1;
    static constexpr std::uint32_t kTexture = 1;
    static constexpr std::uint32_t kFont = 1;
    static constexpr std::uint32_t kMaterialGraph = 1; // Of the cache of shaders: how they are compiled.
};

} // namespace reality::cooker
