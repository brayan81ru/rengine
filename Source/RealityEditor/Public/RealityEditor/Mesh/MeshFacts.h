#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Aabb.h>

#include <cstdint>
#include <string>
#include <vector>

namespace reality::core
{
class MeshView;
}

namespace reality::editor
{

// What the mesh editor tells of a cooked .rmesh. A copy, so that the file does not stay in memory.
struct MeshFacts
{
    struct Lod
    {
        std::uint32_t m_vertices = 0;
        std::uint32_t m_triangles = 0;
        std::uint32_t m_submeshes = 0;
        float m_error = 0.0f; // MeshLod::m_error.
    };

    struct Slot
    {
        std::string m_name{}; // May be empty or repeated.
        core::AssetId m_material{}; // Zero: the default material.
        std::uint32_t m_triangles = 0; // Of LOD 0.
    };

    core::Aabb m_bounds{}; // In mesh space, meters.
    std::vector<Lod> m_lods{};
    std::vector<Slot> m_slots{};
    std::uint32_t m_clusters = 0; // Meshlets of all the levels. 0: it has none, and is drawn with its LODs.
    std::uint32_t m_clusterGroups = 0;
    bool m_hasSecondTexCoords = false;
    bool m_hasColors = false;

    static MeshFacts Read(const core::MeshView& mesh);
};

} // namespace reality::editor
