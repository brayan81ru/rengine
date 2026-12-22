#pragma once

#include "Resources/MaterialSamplers.h"

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>

namespace reality::renderer
{

struct RendererContext;

// The descriptor set shared by all the shaders that draw meshes, after those of the bindless tables. Declared in
// Shaders/Scene/MeshBindings.hlsli. Every offset of the layout is 0, so a slot is the binding of the shader:
//
//   0  ConstantBuffer<ViewConstants>
//   1  StructuredBuffer<InstanceData>
//   2  StructuredBuffer<MaterialData>
//   3  SamplerState[MaterialSamplers::kCount]
//   -  push constants, DrawConstants (slot 4 for NVRHI)
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class MeshBindings
{
public:
    static constexpr std::uint32_t kViewSlot = 0;
    static constexpr std::uint32_t kInstancesSlot = 1;
    static constexpr std::uint32_t kMaterialsSlot = 2;
    static constexpr std::uint32_t kSamplersSlot = 3;
    static constexpr std::uint32_t kPushConstantsSlot = 4;

    // nullptr, with the reason logged, if the layout or a sampler could not be created.
    static std::unique_ptr<MeshBindings> Create(const RendererContext& context);

    MeshBindings(const MeshBindings&) = delete;
    MeshBindings& operator=(const MeshBindings&) = delete;

    // Makes the set again only if a buffer is another one. Once per frame, before Get. false, with the reason logged,
    // if it failed: do not draw.
    bool Update(nvrhi::IBuffer& view, nvrhi::IBuffer& instances, nvrhi::IBuffer& materials);

    nvrhi::IBindingSet* Get() const noexcept { return m_set.Get(); }
    const nvrhi::BindingLayoutHandle& GetLayout() const noexcept { return m_layout; }

private:
    explicit MeshBindings(const RendererContext& context) noexcept;

    const RendererContext& m_context;
    MaterialSamplers m_samplers;
    nvrhi::BindingLayoutHandle m_layout;
    nvrhi::BindingSetHandle m_set; // It keeps the three buffers alive.
    // Those of m_set, to compare.
    nvrhi::IBuffer* m_view = nullptr;
    nvrhi::IBuffer* m_instances = nullptr;
    nvrhi::IBuffer* m_materials = nullptr;
};

} // namespace reality::renderer
