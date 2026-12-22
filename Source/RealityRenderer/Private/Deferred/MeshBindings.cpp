#include "Deferred/MeshBindings.h"

#include "RendererContext.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/DrawConstants.h"

#include <ShaderLayouts/GBuffer/Mesh.h>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::Mesh::DrawConstants::Matches<DrawConstants>());

} // namespace

MeshBindings::MeshBindings(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<MeshBindings> MeshBindings::Create(const RendererContext& context)
{
    std::unique_ptr<MeshBindings> bindings(new MeshBindings(context));
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::AllGraphics;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kViewSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kInstancesSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kMaterialsSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplersSlot).setSize(MaterialSamplers::kCount))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(DrawConstants)));
    bindings->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!bindings->m_layout || !bindings->m_samplers.Create(context.samplers))
    {
        return nullptr;
    }
    return bindings;
}

bool MeshBindings::Update(nvrhi::IBuffer& view, nvrhi::IBuffer& instances, nvrhi::IBuffer& materials)
{
    if (m_set && m_view == &view && m_instances == &instances && m_materials == &materials)
    {
        return true;
    }
    nvrhi::BindingSetDesc desc;
    desc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kViewSlot, &view))
        .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kInstancesSlot, &instances))
        .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kMaterialsSlot, &materials))
        .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(DrawConstants)));
    for (std::uint32_t i = 0; i < MaterialSamplers::kCount; ++i)
    {
        desc.addItem(nvrhi::BindingSetItem::Sampler(kSamplersSlot, m_samplers.GetAll()[i]).setArrayElement(i));
    }
    // Without the previous one if it fails, whose buffers are not those of this frame.
    m_set = GpuFactory::CreateSet(m_context.device, desc, *m_layout);
    m_view = &view;
    m_instances = &instances;
    m_materials = &materials;
    return m_set != nullptr;
}

} // namespace reality::renderer
