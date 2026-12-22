#pragma once

#include <cstdint>

namespace reality::core
{

// CVar sys.Assets.MaxFileSize, shared by AssetLoader and LooseAssetSource.
//
// Threads: safe from any thread.
class AssetSizeLimit
{
public:
    // Largest accepted file, in bytes.
    static std::uint64_t GetBytes() noexcept;
};

} // namespace reality::core
