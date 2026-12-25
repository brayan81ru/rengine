#pragma once

#include <cstdint>

namespace reality::assetmeta
{

// The layers of a cooking setting, from the weakest to the strongest. An asset always wins over the project, and in each
// of them the most specific one wins. One exception: a size limit (texture MaxDimension, font MaxAtlasDimension) that
// the project gives to a deployment profile also caps what the asset says, and the smaller of both wins.
enum class CookSettingsLayer : std::uint8_t
{
    Default, // The sys.Cooker.* CVars of the run, or the values of the structs.
    Project,
    ProjectPlatform,
    ProjectProfile,
    Asset,
    AssetPlatform,
    AssetProfile,
};

} // namespace reality::assetmeta
