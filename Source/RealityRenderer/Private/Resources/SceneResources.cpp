#include "Resources/SceneResources.h"

#include "RendererContext.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <unordered_set>
#include <variant>

namespace reality::renderer
{
namespace
{

// The limit of rhi::ResourceUploader, in bytes.
std::uint64_t GetMaxPendingBytes()
{
    const core::ICVar* const cvar = core::CVarRegistry::Get().Find("r.Upload.MaxRetainedMemory");
    if (cvar != nullptr)
    {
        const core::CVarValue value = cvar->GetValue();
        if (const std::int32_t* const mebibytes = std::get_if<std::int32_t>(&value))
        {
            return static_cast<std::uint64_t>(std::max(*mebibytes, 0)) << 20;
        }
    }
    REALITY_ASSERT(false);
    return std::numeric_limits<std::uint64_t>::max();
}

} // namespace

SceneResources::SceneResources(const RendererContext& context)
    : m_uploader(context.device)
    , m_textures(context)
{
}

std::unique_ptr<SceneResources> SceneResources::Create(const RendererContext& context,
                                                       const core::MaterialShaderRegistry& registry,
                                                       MaterialPrograms& programs,
                                                       rendercore::GeneratedShaderSource& generated)
{
    std::unique_ptr<SceneResources> resources(new SceneResources(context));
    resources->m_meshes = MeshTables::Create(context);
    resources->m_materials = MaterialLibrary::Create(context, registry, programs, generated, resources->m_uploader);
    if (!resources->m_meshes || !resources->m_materials || !resources->m_uploader.Submit())
    {
        return nullptr;
    }
    return resources;
}

bool SceneResources::Apply(const SceneAssetUpdates& updates)
{
    for (const core::AssetId id : updates.releasedMeshes)
    {
        m_meshes->Release(id);
    }
    std::unordered_set<std::uint64_t> replaced;
    if (!updates.releasedMaterials.empty())
    {
        for (const core::AssetHandle<core::MaterialView>& material : updates.loadedMaterials)
        {
            replaced.insert(material.GetId().m_value);
        }
    }
    for (const core::AssetId id : updates.releasedMaterials)
    {
        replaced.contains(id.m_value) ? m_materials->BeginReplacement(id) : m_materials->Release(id);
    }
    for (const core::AssetId id : updates.releasedTextures)
    {
        // What is still drawn may read it.
        m_materials->IsReplacing() ? m_textures.Retire(id) : m_textures.Release(id);
    }

    // What cannot be created is logged by each one, and counts as missing.
    const std::uint64_t maxPendingBytes = GetMaxPendingBytes();
    bool isSubmitted = true;
    const auto submitIfLarge = [&] {
        if (m_uploader.GetPendingBytes() > maxPendingBytes)
        {
            isSubmitted = m_uploader.Submit() && isSubmitted;
        }
    };
    for (const core::AssetHandle<core::TextureView>& texture : updates.loadedTextures)
    {
        const core::TextureView* const view = texture.Get();
        REALITY_ASSERT(view != nullptr);
        if (view != nullptr)
        {
            m_textures.Load(texture.GetId(), *view, m_uploader);
            submitIfLarge();
        }
    }
    for (const core::AssetHandle<core::MaterialView>& material : updates.loadedMaterials)
    {
        const core::MaterialView* const view = material.Get();
        REALITY_ASSERT(view != nullptr);
        if (view != nullptr)
        {
            m_materials->Load(material.GetId(), *view, m_textures);
        }
    }
    for (const core::AssetHandle<core::MeshView>& mesh : updates.loadedMeshes)
    {
        const core::MeshView* const view = mesh.Get();
        REALITY_ASSERT(view != nullptr);
        if (view != nullptr)
        {
            m_meshes->Load(mesh.GetId(), *view, m_uploader);
            submitIfLarge();
        }
    }

    for (const MaterialParameterChange& change : updates.materialParameters)
    {
        m_materials->ChangeParameter(change);
    }

    isSubmitted = m_materials->Upload(m_uploader) && isSubmitted;
    return m_uploader.Submit() && isSubmitted;
}

bool SceneResources::FinishReplacements()
{
    const bool isChanged = m_materials->FinishReplacements();
    if (!m_materials->IsReplacing())
    {
        m_textures.FreeRetired();
    }
    return isChanged;
}

} // namespace reality::renderer
