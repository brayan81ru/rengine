#pragma once

#include <cstdint>

namespace reality::core
{

// Progress of a load. It changes only once, from Pending to one of the others.
enum class AssetLoadStatus : std::uint8_t
{
    Pending,
    Ready,
    Failed, // See AssetLoadError.
};

} // namespace reality::core
