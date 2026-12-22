#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Formats/AssetId.h>

#include <cstdint>

namespace reality::engine
{

// An asset that the scene is using. Data: what is kept of it besides.
//
// Its states: loading (handle not null), announced to the renderer, or failed (neither). See TrackedAssets.
template <core::AssetView T, class Data>
struct TrackedAsset
{
    core::AssetId id;
    core::AssetHandle<T> handle;
    std::uint64_t lastUsedFrame = 0;
    bool isAnnounced = false;
    Data data{};
};

} // namespace reality::engine
