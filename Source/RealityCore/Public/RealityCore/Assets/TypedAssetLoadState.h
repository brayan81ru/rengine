#pragma once

#include <RealityCore/Assets/AssetLoadState.h>
#include <RealityCore/Assets/AssetView.h>

#include <cstddef>
#include <span>

namespace reality::core
{

// AssetLoadState with the view of its type of asset. Internal to AssetLoader and AssetHandle.
template <AssetView T>
class TypedAssetLoadState final : public AssetLoadState
{
public:
    using AssetLoadState::AssetLoadState;

    // Only if the status is Ready.
    const T& GetView() const noexcept { return m_view; }

private:
    AssetReadResult OpenView(std::span<const std::byte> file) noexcept override { return T::Open(file, m_view); }

    T m_view;
};

} // namespace reality::core
