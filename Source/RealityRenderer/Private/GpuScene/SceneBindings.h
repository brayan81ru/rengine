#pragma once

#include "Resources/MaterialSamplers.h"

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <memory>

namespace reality::renderer
{

class GpuScene;
class MeshTables;
struct RendererContext;

// The descriptor set with the whole scene, after those of the bindless tables: every shader that culls or draws meshes
// uses it. Declared in Shaders/Scene/SceneBindings.hlsli.
// Every offset of the layout is 0, so a slot is the binding of the shader:
//
//   0  ConstantBuffer<ViewConstants>
//   1  StructuredBuffer<GpuInstanceData>
//   2  StructuredBuffer<float4>             translations, relative to the camera
//   3  StructuredBuffer<InstanceDrawData>
//   4  StructuredBuffer<uint>               DrawBatches::GetCommandIndices
//   5  StructuredBuffer<GpuMeshData>
//   6  StructuredBuffer<GpuLodData>
//   7  StructuredBuffer<GpuCluster>
//   8  StructuredBuffer<GpuClusterGroup>
//   9  StructuredBuffer<GpuClusterNode>
//   10 ByteAddressBuffer                  blocks of MaterialLibrary
//   11 SamplerState[MaterialSamplers::kCount]
//   12 StructuredBuffer<GpuPreviousTransform>
//
// Visible to all the stages. What only one pass needs goes in a set of its own, the next one, with slots from
// kFirstPassSlot on, because NVRHI does not accept a slot twice in a pipeline; the push constants too. A shader that uses
// them has kCount samplers, and a stage can have 16: those of a pass are at most 6.
//
// Only the buffers of GpuScene are declared in the graph, with SceneBufferIds: the others never change of state.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class SceneBindings
{
public:
    static constexpr std::uint32_t kViewSlot = 0;
    static constexpr std::uint32_t kInstancesSlot = 1;
    static constexpr std::uint32_t kTranslationsSlot = 2;
    static constexpr std::uint32_t kDrawsSlot = 3;
    static constexpr std::uint32_t kCommandIndicesSlot = 4;
    static constexpr std::uint32_t kMeshesSlot = 5;
    static constexpr std::uint32_t kLodsSlot = 6;
    static constexpr std::uint32_t kClustersSlot = 7;
    static constexpr std::uint32_t kGroupsSlot = 8;
    static constexpr std::uint32_t kNodesSlot = 9;
    static constexpr std::uint32_t kMaterialsSlot = 10;
    static constexpr std::uint32_t kSamplersSlot = 11;
    static constexpr std::uint32_t kPreviousTransformsSlot = 12;
    static constexpr std::uint32_t kFirstPassSlot = 16;

    // nullptr, with the reason logged, if the layout or a sampler could not be created.
    static std::unique_ptr<SceneBindings> Create(const RendererContext& context);

    SceneBindings(const SceneBindings&) = delete;
    SceneBindings& operator=(const SceneBindings&) = delete;

    // Makes the set again only if a buffer is another one. Once per frame, after GpuScene::AddUploadPass and before
    // Get. false, with the reason logged, if it failed: do not draw.
    bool Update(nvrhi::IBuffer& view, const GpuScene& scene, const MeshTables& meshes, nvrhi::IBuffer& materials);

    nvrhi::IBindingSet* Get() const noexcept { return m_set.Get(); }
    // Elements of the buffer that the set has in one of the slots of structured buffers, for shaders that check their
    // indices. 0 if there is no set.
    std::uint32_t GetCapacity(std::uint32_t slot) const noexcept;
    const nvrhi::BindingLayoutHandle& GetLayout() const noexcept { return m_layout; }

private:
    static constexpr std::uint32_t kBufferCount = kPreviousTransformsSlot + 1; // The one of the samplers is empty.

    explicit SceneBindings(const RendererContext& context) noexcept;

    const RendererContext& m_context;
    MaterialSamplers m_samplers;
    nvrhi::BindingLayoutHandle m_layout;
    nvrhi::BindingSetHandle m_set; // It keeps the buffers alive.
    std::array<nvrhi::IBuffer*, kBufferCount> m_buffers{}; // Those of m_set, by slot, to compare.
};

} // namespace reality::renderer
