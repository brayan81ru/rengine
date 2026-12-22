#pragma once

#include "Deferred/MeshDraw.h"
#include "ShaderTypes/InstanceData.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reality::renderer
{

class MaterialResources;
class MeshResources;
class RelativeScene;
struct SceneProxy;

// What the geometry passes draw in a frame: chooses what is visible, its level of detail and its order. Only the CPU:
// it needs no device to be tested, except for the resources it is given.
//
// Ownership: SceneRenderer, which reuses it: after the first frames it allocates nothing.
// Threads: the Render Thread.
class MeshDrawList
{
public:
    // Replaces everything. relative: built from scene, which has a camera.
    // - A mesh that is not in meshes is left out, and so are the submeshes whose material blends.
    // - With isCulling, also those whose bounds are out of the view, see core::Frustum.
    // - lod: limited to the last one of each mesh.
    //
    // Order of the draws: by variant, index buffer, material and place in the scene; the same in every run for the
    // same scene, so not by the address of the buffers but by the order in which they appear.
    void Build(const SceneProxy& scene, const RelativeScene& relative, const MeshResources& meshes,
               const MaterialResources& materials, std::uint32_t lod, bool isCulling);

    // Valid until the next Build. DrawConstants::instanceIndex is a position in GetInstances.
    std::span<const InstanceData> GetInstances() const noexcept { return m_instances; }
    std::span<const MeshDraw> GetDraws() const noexcept { return m_draws; }

    // Those of GetDraws whose MeshProxy::isSelected, in the same order, for the outline.
    std::span<const MeshDraw> GetSelectedDraws() const noexcept { return m_selectedDraws; }

    std::uint32_t GetCulledCount() const noexcept { return m_culledCount; }

private:
    // A draw with what orders it.
    struct SortedDraw
    {
        MeshDraw draw;
        std::uint32_t order = 0; // Place in the scene.
        std::uint32_t bufferOrder = 0; // The order of the first draw with its index buffer.
        bool isSelected = false; // MeshProxy::isSelected.
    };

    std::vector<InstanceData> m_instances;
    std::vector<MeshDraw> m_draws;
    std::vector<MeshDraw> m_selectedDraws;
    std::vector<SortedDraw> m_sorted; // Working memory of Build.
    std::uint32_t m_culledCount = 0;
};

} // namespace reality::renderer
