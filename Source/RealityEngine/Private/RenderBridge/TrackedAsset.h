#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Formats/AssetId.h>

#include <cstdint>

namespace reality::engine
{

// An asset that the scene is using. Data: what is kept of it besides.
//
// Its states: loading (handle not null), announced to the renderer, or failed (neither). See TrackedAssets.
// Besides, next is not null while another file is to take its place, see AssetReplacement.
template <core::AssetView T, class Data>
struct TrackedAsset
{
    core::AssetId id{};
    core::AssetHandle<T> handle{};
    core::AssetHandle<T> next{};
    std::uint64_t lastUsedFrame = 0;
    std::uint64_t lastView = 0; // The last RenderAssets::BeginView that used it. 0: none.
    bool isOnlyOfViews = true; // Until something else uses it.
    bool isAnnounced = false;
    Data data{};
};

} // namespace reality::engine
