#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/AssetType.h>

#include <cstddef>
#include <span>

namespace reality::core
{

// Reads the container of a .rscene or a .rprefab in place. An AssetView. engine::SceneSerializer reads the archive.
//
// The member functions are defined in SceneFileView.cpp for the two instantiations below.
//
// Ownership: none; the file must outlive it and everything it returns. It never allocates.
// Threads: immutable once open.
template <AssetType Type>
    requires(Type == AssetType::Scene || Type == AssetType::Prefab)
class SceneFileView
{
public:
    static constexpr AssetType kAssetType = Type;

    SceneFileView() noexcept = default; // Empty.

    // The checks of docs/formats/README.md and SceneSection. Of the archive, only that it is not empty.
    //
    // file: aligned to AssetFileHeader::kSectionAlignment (asserted), as AssetBuffer is.
    [[nodiscard]] static AssetReadResult Open(std::span<const std::byte> file, SceneFileView& view) noexcept;

    std::span<const AssetId> GetDependencies() const noexcept { return m_dependencies; }
    std::span<const std::byte> GetArchive() const noexcept { return m_archive; }

private:
    std::span<const AssetId> m_dependencies;
    std::span<const std::byte> m_archive;
};

using SceneView = SceneFileView<AssetType::Scene>;
using PrefabView = SceneFileView<AssetType::Prefab>;

extern template class SceneFileView<AssetType::Scene>;
extern template class SceneFileView<AssetType::Prefab>;

} // namespace reality::core
