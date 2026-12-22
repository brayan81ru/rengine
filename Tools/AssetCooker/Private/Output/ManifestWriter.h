#pragma once

#include <Output/CookedAsset.h>

#include <cstddef>
#include <vector>

namespace reality::cooker
{

class ManifestWriter
{
public:
    // Bytes of Assets.rmanifest. The paths and ids of the assets must be unique (AssetPathRegistry), they
    // must not be empty, and every dependency must be one of them.
    static std::vector<std::byte> Write(const std::vector<CookedAsset>& assets);
};

} // namespace reality::cooker
