#pragma once

#include <RealityCore/Formats/AssetType.h>
#include <RealityEngine/Serialization/SceneError.h>

#include <cstddef>
#include <span>
#include <vector>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{

struct SceneData;

// Converts SceneData to and from the bytes of a file. It touches neither a World nor the disk: AssetLoader reads, with
// core::SceneView and core::PrefabView, and core::FileSystem writes.
//
// Ownership: none. The registry must be frozen, have the types of EngineTypes and outlive it.
// Threads: stateless; safe from any thread as long as nobody modifies the data.
class SceneSerializer
{
public:
    explicit SceneSerializer(const core::TypeRegistry& types) noexcept
        : m_types(&types)
    {
    }

    // Registers SceneData and what it contains. Called by EngineTypes::Register, after TransformComponent.
    static void RegisterTypes(core::TypeRegistry& types);

    // A whole .rscene or .rprefab. The same data always gives the same bytes. type: Scene or Prefab (asserted).
    std::vector<std::byte> Write(const SceneData& data, core::AssetType type) const;

    // archive: SceneFileView::GetArchive. Untrusted: it checks every rule of SceneData and of its members, except what
    // is inside of the archives of the components, which SceneLoader reads. After a failure, data is empty.
    SceneError Read(std::span<const std::byte> archive, core::AssetType type, SceneData& data) const;

private:
    const core::TypeRegistry* m_types;
};

} // namespace reality::engine
