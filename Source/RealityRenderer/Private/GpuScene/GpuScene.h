#pragma once

#include "GpuScene/DrawBatches.h"
#include "GpuScene/PersistentBuffer.h"
#include "GpuScene/RangeAllocator.h"
#include "GpuScene/SceneBufferIds.h"
#include "ShaderTypes/GpuInstanceData.h"
#include "ShaderTypes/GpuPreviousTransform.h"
#include "ShaderTypes/InstanceDrawData.h"
#include "Shadows/StaticCasterChanges.h"

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/Scene/MeshProxy.h>

#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class RelativeScene;
class SceneResources;
struct RendererContext;
struct SceneProxy;

// The objects of the scene in the GPU, from frame to frame. Each one, recognized by MeshProxy::objectId, has a slot: its
// place in the buffers, until it leaves the scene.
//
// The CPU still goes through all the proxies, to know what has changed and to subtract the position of the camera in
// double, but only sends what is different:
// - GpuInstanceData and InstanceDrawData: when the object, its mesh or its materials change.
// - The translation relative to the camera, 16 bytes: when the object or the camera moves.
// - GpuPreviousTransform: while the object moves, and once more when it stops.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class GpuScene
{
public:
    static constexpr std::uint32_t kNoSlot = 0xFFFFFFFF;

    // nullptr, with the reason logged, if a buffer could not be created.
    static std::unique_ptr<GpuScene> Create(const RendererContext& context);

    GpuScene(const GpuScene&) = delete;
    GpuScene& operator=(const GpuScene&) = delete;

    // After every SceneResources::Apply with changes: the next Update looks for the meshes and materials of all the
    // objects again.
    void Invalidate() noexcept { m_isInvalid = true; }

    // The next Update is of another scene: like Invalidate, and nothing has moved, even if an objectId is in both.
    void DropHistory() noexcept
    {
        m_isInvalid = true;
        m_hasHistory = false;
    }

    // Once per frame. relative: built from scene, which has a camera. isUsingClusters: whether the instances of meshes
    // with clusters have kFlagClusters; changing it is like Invalidate. Two proxies with the same objectId are a
    // programming error (asserted; otherwise only the first one is drawn).
    void Update(const SceneProxy& scene, const RelativeScene& relative, const SceneResources& resources,
                bool isUsingClusters);

    // Declares the pass that sends the changes of Update: the first one of the scene. See SceneBufferIds::IsValid.
    // SceneBindings::Update goes after it, because the buffers may have grown.
    SceneBufferIds AddUploadPass(rendercore::RenderGraph& graph);

    // Slots that the shaders go through, from 0: some may be free, without kFlagActive.
    std::uint32_t GetSlotCount() const noexcept { return m_slots.GetEnd(); }

    // By the place in SceneProxy::meshes. kNoSlot if its mesh is not in the GPU.
    std::span<const std::uint32_t> GetProxySlots() const noexcept { return m_proxySlots; }

    // By the place in SceneProxy::meshes, of the last Update: not 0 if its shadow may have changed. It has appeared, moved, or
    // changed its mesh, its materials or whether it casts one.
    std::span<const std::uint8_t> GetMovedProxies() const noexcept { return m_movedProxies; }

    // Of the last Update, for the shadow maps that are kept.
    const StaticCasterChanges& GetStaticCasterChanges() const noexcept { return m_staticChanges; }

    // What the GPU has, for the CPU, such as CpuCulling. Valid until the next Update. By slot, except the draws.
    std::span<const GpuInstanceData> GetInstances() const noexcept;
    std::span<const glm::vec4> GetTranslations() const noexcept;
    std::span<const InstanceDrawData> GetDraws() const noexcept;
    const DrawBatches& GetBatches() const noexcept { return m_batches; }

    // After AddUploadPass.
    nvrhi::IBuffer* GetInstanceBuffer() const noexcept { return m_instances->Get(); }
    nvrhi::IBuffer* GetTranslationBuffer() const noexcept { return m_translations->Get(); }
    nvrhi::IBuffer* GetDrawBuffer() const noexcept { return m_draws->Get(); }
    nvrhi::IBuffer* GetCommandIndexBuffer() const noexcept { return m_commandIndices->Get(); }
    nvrhi::IBuffer* GetPreviousTransformBuffer() const noexcept { return m_previousTransforms->Get(); }

private:
    // What was sent of an object, to compare.
    struct Object
    {
        MeshProxy proxy;
        std::vector<core::AssetId> materials;
        std::uint32_t slot = 0;
        std::uint32_t firstDraw = 0;
        std::uint32_t drawCount = 0;
        std::uint32_t casterFlags = 0; // Those of GpuInstanceData about shadows.
        bool hasOpaque = false; // Some submesh does not blend.
        bool isMoving = false; // Its GpuPreviousTransform differs from where it is.
        std::uint64_t lastFrame = 0; // The last Update in which it was in the scene.
    };

    explicit GpuScene(const RendererContext& context);

    // proxy: where it is seen now, or where it was.
    void AddStaticChange(const MeshProxy& proxy);

    // rows: of localToWorld in the previous frame. offset: the position of then minus the one of now.
    void WritePreviousTransform(std::uint32_t slot, const glm::vec4 (&rows)[3], const glm::dvec3& offset);

    const RendererContext& m_context;
    // Filled by Create: an object that exists has all of them.
    std::unique_ptr<PersistentBuffer> m_instances;
    std::unique_ptr<PersistentBuffer> m_translations;
    std::unique_ptr<PersistentBuffer> m_draws;
    std::unique_ptr<PersistentBuffer> m_commandIndices;
    std::unique_ptr<PersistentBuffer> m_previousTransforms;

    std::unordered_map<std::uint64_t, Object> m_objects; // By MeshProxy::objectId.
    RangeAllocator m_slots;
    RangeAllocator m_drawRanges;
    DrawBatches m_batches;
    std::vector<std::uint32_t> m_proxySlots;
    std::vector<std::uint8_t> m_movedProxies;
    std::vector<std::uint32_t> m_unusedBatches; // Of the object being changed by Update. Kept for its memory.
    StaticCasterChanges m_staticChanges;
    std::uint64_t m_frame = 0;
    bool m_isUsingClusters = false;
    bool m_isInvalid = false;
    bool m_hasHistory = true; // See DropHistory.
};

} // namespace reality::renderer
