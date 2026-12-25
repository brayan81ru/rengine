#include "GpuScene/SceneBindings.h"

#include "GpuScene/GpuScene.h"
#include "GpuScene/MeshTables.h"
#include "RendererContext.h"
#include "Resources/BindingLayoutCache.h"
#include "Resources/GpuFactory.h"

#include <RealityCore/Assert/Assert.h>

namespace reality::renderer
{

SceneBindings::SceneBindings(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<SceneBindings> SceneBindings::Create(const RendererContext& context)
{
    std::unique_ptr<SceneBindings> bindings(new SceneBindings(context));
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::All;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kViewSlot));
    static_assert(kViewSlot == 0 && kInstancesSlot == 1);
    for (std::uint32_t slot = kInstancesSlot; slot < kBufferCount; ++slot)
    {
        if (slot == kSamplersSlot)
        {
            continue;
        }
        desc.addItem(slot == kMaterialsSlot ? nvrhi::BindingLayoutItem::RawBuffer_SRV(slot)
                                            : nvrhi::BindingLayoutItem::StructuredBuffer_SRV(slot));
    }
    desc.addItem(nvrhi::BindingLayoutItem::Sampler(kSamplersSlot).setSize(MaterialSamplers::kCount));
    bindings->m_layout = BindingLayoutCache::GetOrCreate(context, desc);
    if (!bindings->m_layout || !bindings->m_samplers.Create(context.samplers))
    {
        return nullptr;
    }
    return bindings;
}

bool SceneBindings::Update(nvrhi::IBuffer& view, const GpuScene& scene, const MeshTables& meshes,
                           nvrhi::IBuffer& materials)
{
    std::array<nvrhi::IBuffer*, kBufferCount> buffers{};
    buffers[kViewSlot] = &view;
    buffers[kInstancesSlot] = scene.GetInstanceBuffer();
    buffers[kTranslationsSlot] = scene.GetTranslationBuffer();
    buffers[kDrawsSlot] = scene.GetDrawBuffer();
    buffers[kCommandIndicesSlot] = scene.GetCommandIndexBuffer();
    buffers[kMeshesSlot] = meshes.GetMeshTable();
    buffers[kLodsSlot] = meshes.GetLodTable();
    buffers[kClustersSlot] = meshes.GetClusterTable();
    buffers[kGroupsSlot] = meshes.GetGroupTable();
    buffers[kNodesSlot] = meshes.GetNodeTable();
    buffers[kMaterialsSlot] = &materials;
    buffers[kPreviousTransformsSlot] = scene.GetPreviousTransformBuffer();
    if (m_set && buffers == m_buffers)
    {
        return true;
    }

    nvrhi::BindingSetDesc desc;
    desc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kViewSlot, &view));
    for (std::uint32_t slot = kInstancesSlot; slot < kBufferCount; ++slot)
    {
        if (slot == kSamplersSlot)
        {
            continue;
        }
        desc.addItem(slot == kMaterialsSlot ? nvrhi::BindingSetItem::RawBuffer_SRV(slot, buffers[slot])
                                            : nvrhi::BindingSetItem::StructuredBuffer_SRV(slot, buffers[slot]));
    }
    for (std::uint32_t i = 0; i < MaterialSamplers::kCount; ++i)
    {
        desc.addItem(nvrhi::BindingSetItem::Sampler(kSamplersSlot, m_samplers.GetAll()[i]).setArrayElement(i));
    }
    // Without the previous one if it fails, whose buffers are not those of this frame.
    m_set = GpuFactory::CreateSet(m_context.device, desc, *m_layout);
    m_buffers = buffers;
    return m_set != nullptr;
}

std::uint32_t SceneBindings::GetCapacity(std::uint32_t slot) const noexcept
{
    const bool isStructured = slot >= kInstancesSlot && slot < kBufferCount && slot != kMaterialsSlot
        && slot != kSamplersSlot;
    REALITY_ASSERT(isStructured);
    if (!m_set || !isStructured)
    {
        return 0;
    }
    const nvrhi::BufferDesc& desc = m_buffers[slot]->getDesc();
    return static_cast<std::uint32_t>(desc.byteSize / desc.structStride);
}

} // namespace reality::renderer
