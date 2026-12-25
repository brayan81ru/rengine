#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Formats/AssetId.h>

#include <cstdint>
#include <unordered_map>

namespace reality::core
{
class AssetLoader;
}

namespace reality::editor
{

// The meshes in the CPU, to pick their triangles: the renderer only keeps them in the GPU. They are loaded the first time
// that a ray meets their box.
//
// CVar sys.Editor.Picking.MaxMeshes: how many it keeps; those not used for longer are forgotten first. Defaults to 64, at
// least 1.
//
// Ownership: SceneSession. The loader must outlive it. Threads: the Game Thread. It never waits.
class PickMeshes
{
public:
    explicit PickMeshes(core::AssetLoader& loader) noexcept
        : m_loader(loader)
    {
    }

    PickMeshes(const PickMeshes&) = delete;
    PickMeshes& operator=(const PickMeshes&) = delete;

    // Starts the load if it is not there. Ask for its state to the handle. mesh: not zero (asserted).
    core::AssetHandle<core::MeshView> Request(core::AssetId mesh);

private:
    struct Entry
    {
        core::AssetHandle<core::MeshView> handle{};
        std::uint64_t lastUse = 0;
    };

    core::AssetLoader& m_loader;
    std::unordered_map<std::uint64_t, Entry> m_entries; // By AssetId::m_value.
    std::uint64_t m_useCount = 0;
};

} // namespace reality::editor
