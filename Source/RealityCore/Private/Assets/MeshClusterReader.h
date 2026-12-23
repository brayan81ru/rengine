#pragma once

#include <RealityCore/Assets/AssetContainer.h>
#include <RealityCore/Assets/MeshClusterStreams.h>
#include <RealityCore/Formats/MeshLod.h>

namespace reality::core
{

// The hierarchy of clusters of a .rmesh, for MeshView::Open.
class MeshClusterReader
{
public:
    MeshClusterReader() = delete;

    // The checks of "Validación propia" of docs/formats/rmesh.md. false: the file is corrupt. Without any of the
    // sections, true and empty streams. lod0: already checked.
    [[nodiscard]] static bool Read(const AssetContainer& container, const MeshLod& lod0,
                                   MeshClusterStreams& streams) noexcept;
};

} // namespace reality::core
