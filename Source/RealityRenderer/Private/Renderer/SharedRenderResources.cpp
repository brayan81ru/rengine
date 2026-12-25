#include "Renderer/SharedRenderResources.h"

#include "Material/MaterialPrograms.h"
#include "RayTracing/RayTracingMeshes.h"
#include "RendererLogCategories.h"
#include "Resources/SceneResources.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>

namespace reality::renderer
{
namespace
{

bool HasChanges(const SceneAssetUpdates& updates) noexcept
{
    return !updates.loadedMeshes.empty() || !updates.loadedMaterials.empty() || !updates.loadedTextures.empty()
        || !updates.releasedMeshes.empty() || !updates.releasedMaterials.empty() || !updates.releasedTextures.empty();
}

} // namespace

SharedRenderResources::SharedRenderResources(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                             rhi::BindlessTables& tables, rhi::SamplerCache& samplers,
                                             const core::MaterialShaderRegistry& registry,
                                             rendercore::GeneratedShaderSource& generated)
    : m_registry(registry)
    , m_generated(generated)
    , m_bindingSets(device)
    , m_layouts(device)
    , m_context{device, pipelines, tables, samplers, m_bindingSets, rhi::RayTracingSupport::IsEnabled(device.GetCaps()),
                &m_layouts}
{
}

SharedRenderResources::~SharedRenderResources() = default;

bool SharedRenderResources::AddPasses(std::span<IMaterialPass* const> passes)
{
    if (m_programs)
    {
        m_programs->AddPasses(passes);
        return true;
    }
    m_programs = MaterialPrograms::Create(m_registry, passes);
    if (!m_programs)
    {
        return false;
    }
    m_resources = SceneResources::Create(m_context, m_registry, *m_programs, m_generated);
    if (!m_resources)
    {
        return false;
    }
    if (m_context.isRayTracing)
    {
        m_rayTracingMeshes = RayTracingMeshes::Create(m_context); // Without it the renderer works the same.
    }
    return true;
}

void SharedRenderResources::RemovePasses(std::span<IMaterialPass* const> passes) noexcept
{
    if (m_programs)
    {
        m_programs->RemovePasses(passes);
    }
}

bool SharedRenderResources::Apply(const SceneAssetUpdates& updates)
{
    m_bindingSets.BeginFrame();
    m_areAssetsReady = m_resources->Apply(updates);
    if (HasChanges(updates))
    {
        ++m_version;
    }
    if (m_rayTracingMeshes && m_areAssetsReady)
    {
        m_rayTracingMeshes->ApplyAssets(updates, m_resources->GetMeshes());
    }
    else if (m_rayTracingMeshes)
    {
        REALITY_LOG(LogRenderer, Error, "The meshes could not be uploaded: ray tracing is disabled");
        m_rayTracingMeshes.reset();
    }
    m_programs->Update();
    if (m_resources->FinishReplacements())
    {
        ++m_version;
    }
    return m_areAssetsReady;
}

} // namespace reality::renderer
