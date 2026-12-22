#pragma once

#include <RealityCore/Formats/AssetReadResult.h>

#include <cstdint>

namespace reality::core
{

// Why an asset could not be loaded.
enum class AssetLoadError : std::uint8_t
{
    None,
    NotFound, // The source does not have that id, or has no manifest.
    WrongType, // The asset exists, but it is of another AssetType.
    TooLarge, // Larger than sys.Assets.MaxFileSize.
    OutOfMemory,
    ReadFailed, // The file is missing or the system could not read it.
    Cancelled, // The AssetLoader was destroyed first.

    // The content is not valid: the values of AssetReadResult.
    WrongFormat,
    UnsupportedVersion,
    UnsupportedFeature,
    Corrupt,
};

constexpr AssetLoadError ToAssetLoadError(AssetReadResult result) noexcept
{
    switch (result)
    {
    case AssetReadResult::Success:
        return AssetLoadError::None;
    case AssetReadResult::WrongFormat:
        return AssetLoadError::WrongFormat;
    case AssetReadResult::UnsupportedVersion:
        return AssetLoadError::UnsupportedVersion;
    case AssetReadResult::UnsupportedFeature:
        return AssetLoadError::UnsupportedFeature;
    case AssetReadResult::Corrupt:
        break;
    }
    return AssetLoadError::Corrupt;
}

} // namespace reality::core
