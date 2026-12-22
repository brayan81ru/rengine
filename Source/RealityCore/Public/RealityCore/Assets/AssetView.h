#pragma once

#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/AssetType.h>

#include <concepts>
#include <cstddef>
#include <span>

namespace reality::core
{

// How to read one type of asset, for AssetLoader: MeshView, TextureView and MaterialView. A module above Core
// may add the view of its own format without changing the loader.
//
// - kAssetType: exactly one view for each AssetType, because the loader finds the loads in progress by id.
// - Open: checks the whole file, which is untrusted, and makes view refer to it, without copying the content.
//   view only changes on Success. The file must outlive the view and what it returns.
template <class T>
concept AssetView = std::default_initializable<T> && requires(std::span<const std::byte> file, T& view) {
    { T::kAssetType } -> std::convertible_to<AssetType>;
    { T::Open(file, view) } noexcept -> std::same_as<AssetReadResult>;
};

} // namespace reality::core
