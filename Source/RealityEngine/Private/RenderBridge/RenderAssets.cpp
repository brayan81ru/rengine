#include <RealityEngine/RenderBridge/RenderAssets.h>

#include "TrackedAssets.h"
#include "TrackedMaterial.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>

#include <algorithm>
#include <cstdint>
#include <variant>

namespace reality::engine
{
namespace
{

core::CVar<std::int32_t> CVarRetainedFrames("r.RenderAssets.RetainedFrames", 300,
                                            "Frames without use after which an asset is released.");

// If the load of the entry has just succeeded, announces it. If it has failed, the entry stays as failed.
template <class Entry, class Handle>
void Announce(Entry& entry, std::vector<Handle>& loaded)
{
    if (entry.handle.IsNull())
    {
        return;
    }
    const core::AssetLoadStatus status = entry.handle.GetStatus();
    if (status == core::AssetLoadStatus::Pending)
    {
        return;
    }
    if (status == core::AssetLoadStatus::Ready)
    {
        loaded.push_back(entry.handle);
        entry.isAnnounced = true;
    }
    entry.handle = {};
}

void CopyInfo(const core::MeshView& view, RenderMeshInfo& info)
{
    const core::MeshInfo& mesh = view.GetInfo();
    info.bounds = core::Aabb(glm::vec3(mesh.m_boundsMin[0], mesh.m_boundsMin[1], mesh.m_boundsMin[2]),
                             glm::vec3(mesh.m_boundsMax[0], mesh.m_boundsMax[1], mesh.m_boundsMax[2]));
    for (const core::MeshMaterialSlot& slot : view.GetMaterialSlots())
    {
        info.materials.push_back(slot.m_material);
    }
}

} // namespace

struct RenderAssets::Impl
{
    explicit Impl(core::AssetLoader& assetLoader) noexcept
        : loader(assetLoader)
    {
    }

    core::AssetLoader& loader;
    TrackedAssets<core::MeshView, RenderMeshInfo> meshes;
    TrackedAssets<core::MaterialView, TrackedMaterial> materials;
    TrackedAssets<core::TextureView, std::monostate> textures;
    std::uint64_t frame = 0;

    // Once the file of a material is there, its textures start to load.
    void RequestTextures()
    {
        for (auto* const material : materials.GetAll())
        {
            const core::MaterialView* const view = material->handle.Get();
            if (view == nullptr || material->data.areTexturesRequested)
            {
                continue;
            }
            material->data.areTexturesRequested = true;
            for (const core::MaterialTexture& texture : view->GetTextures())
            {
                material->data.textures.push_back(texture.m_texture);
                // As used as the material, so that it is never released before it.
                textures.Use(loader, texture.m_texture, material->lastUsedFrame);
            }
        }
    }

    void AnnounceMaterials(renderer::SceneAssetUpdates& updates)
    {
        for (auto* const material : materials.GetAll())
        {
            // Without its textures requested it is still loading, or it has failed: even if it has become ready
            // since RequestTextures, it waits for the next frame.
            if (!material->data.areTexturesRequested)
            {
                if (!material->handle.IsNull() && material->handle.GetStatus() == core::AssetLoadStatus::Failed)
                {
                    material->handle = {};
                }
                continue;
            }
            const bool isLoading = std::ranges::any_of(material->data.textures, [this](core::AssetId id) {
                const auto* const texture = textures.Find(id);
                return texture != nullptr && !texture->handle.IsNull();
            });
            if (!isLoading)
            {
                Announce(*material, updates.loadedMaterials);
            }
        }
    }

    void AnnounceMeshes(renderer::SceneAssetUpdates& updates)
    {
        for (auto* const mesh : meshes.GetAll())
        {
            if (mesh->handle.IsNull())
            {
                continue;
            }
            // Once: a load may finish at any moment, and what is announced needs its info.
            const core::AssetLoadStatus status = mesh->handle.GetStatus();
            if (status == core::AssetLoadStatus::Ready)
            {
                CopyInfo(*mesh->handle.Get(), mesh->data);
                updates.loadedMeshes.push_back(mesh->handle);
                mesh->isAnnounced = true;
            }
            if (status != core::AssetLoadStatus::Pending)
            {
                mesh->handle = {};
            }
        }
    }
};

RenderAssets::RenderAssets(core::AssetLoader& loader)
    : m_impl(std::make_unique<Impl>(loader))
{
}

RenderAssets::~RenderAssets() = default;

void RenderAssets::Update(renderer::SceneAssetUpdates& updates)
{
    Impl& impl = *m_impl;
    ++impl.frame;
    const auto retained = static_cast<std::uint64_t>(std::max(CVarRetainedFrames.Get(), 1));
    impl.meshes.Release(impl.frame, retained, updates.releasedMeshes);
    impl.materials.Release(impl.frame, retained, updates.releasedMaterials);
    impl.textures.Release(impl.frame, retained, updates.releasedTextures);

    // Textures before materials, which are announced after them or together.
    impl.RequestTextures();
    for (auto* const texture : impl.textures.GetAll())
    {
        Announce(*texture, updates.loadedTextures);
    }
    impl.AnnounceMaterials(updates);
    impl.AnnounceMeshes(updates);
}

const RenderMeshInfo* RenderAssets::UseMesh(core::AssetId mesh)
{
    REALITY_ASSERT(mesh.m_value != 0);
    if (mesh.m_value == 0)
    {
        return nullptr;
    }
    const auto& entry = m_impl->meshes.Use(m_impl->loader, mesh, m_impl->frame);
    return entry.isAnnounced ? &entry.data : nullptr;
}

core::AssetId RenderAssets::UseMaterial(core::AssetId material)
{
    if (material.m_value == 0)
    {
        return {};
    }
    Impl& impl = *m_impl;
    const auto& entry = impl.materials.Use(impl.loader, material, impl.frame);
    for (const core::AssetId texture : entry.data.textures)
    {
        impl.textures.Use(impl.loader, texture, impl.frame);
    }
    return entry.isAnnounced ? material : core::AssetId{};
}

core::AssetId RenderAssets::UseTexture(core::AssetId texture)
{
    if (texture.m_value == 0)
    {
        return {};
    }
    Impl& impl = *m_impl;
    return impl.textures.Use(impl.loader, texture, impl.frame).isAnnounced ? texture : core::AssetId{};
}

} // namespace reality::engine
