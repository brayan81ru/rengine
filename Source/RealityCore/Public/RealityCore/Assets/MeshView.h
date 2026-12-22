#pragma once

#include <RealityCore/Assets/AssetStrings.h>
#include <RealityCore/Assets/MeshClusterStreams.h>
#include <RealityCore/Assets/MeshLodStreams.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Formats/FileString.h>
#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Formats/MeshInfo.h>
#include <RealityCore/Formats/MeshLod.h>
#include <RealityCore/Formats/MeshMaterialSlot.h>
#include <RealityCore/Formats/MeshSubmesh.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reality::core
{

// Reads a .rmesh in place. An AssetView.
//
// Ownership: none; the file must outlive it and everything it returns. It never allocates.
// Threads: immutable once open.
class MeshView
{
public:
    static constexpr AssetType kAssetType = AssetType::Mesh;

    MeshView() noexcept = default; // Without LODs.

    // All the checks of docs/formats/README.md and rmesh.md, the values of the indices included. Those of the
    // vertices are not read in any build: a position that is not finite gives a wrong image, not a bad access.
    //
    // file: aligned to AssetFileHeader::kSectionAlignment (asserted), as AssetBuffer is.
    [[nodiscard]] static AssetReadResult Open(std::span<const std::byte> file, MeshView& view) noexcept;

    const MeshInfo& GetInfo() const noexcept { return m_info; }
    std::span<const MeshMaterialSlot> GetMaterialSlots() const noexcept { return m_materialSlots; }

    // From the most to the least detailed.
    std::span<const MeshLod> GetLods() const noexcept { return m_lods; }

    // lod: smaller than GetLods().size() (asserted).
    std::span<const MeshSubmesh> GetSubmeshes(std::uint32_t lod) const noexcept;
    const MeshLodStreams& GetStreams(std::uint32_t lod) const noexcept;

    // Empty if the mesh has no hierarchy of clusters. Ticket 7.4: until then, always.
    const MeshClusterStreams& GetClusters() const noexcept { return m_clusters; }

    // A string of this file, such as MeshMaterialSlot::m_name.
    std::string_view GetString(FileString string) const noexcept { return m_strings.Get(string); }

private:
    MeshInfo m_info;
    std::span<const MeshMaterialSlot> m_materialSlots;
    std::span<const MeshLod> m_lods;
    std::span<const MeshSubmesh> m_submeshes; // Of all the LODs.
    AssetStrings m_strings;
    std::array<MeshLodStreams, MeshFormat::kMaxLodCount> m_streams;
    MeshClusterStreams m_clusters;
};

} // namespace reality::core
