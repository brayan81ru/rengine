#include <RealityEngine/RenderBridge/RenderAssets.h>

#include "Scene/SceneLog.h"
#include "TrackedAssets.h"
#include "TrackedMaterial.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityEngine/RenderBridge/MaterialParameters.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string_view>
#include <variant>

namespace reality::engine
{
namespace
{

core::CVar<std::int32_t> CVarRetainedFrames("r.RenderAssets.RetainedFrames", 300,
                                            "Frames without use after which an asset is released.");
core::CVar<std::int32_t> CVarUploadBudget(
    "r.Loading.UploadBudgetMB", 32,
    "MiB of textures and meshes that a frame gives to the GPU; at least one asset. The rest waits for the next frames.");

// What the copy of a texture costs.
std::uint64_t GetByteSize(const core::TextureView& view) noexcept
{
    std::uint64_t bytes = 0;
    for (std::uint32_t mip = 0; mip < view.GetMipCount(); ++mip)
    {
        const std::uint64_t slices = std::max(view.GetDepth() >> mip, 1u);
        bytes += std::uint64_t{view.GetSubresource(mip).m_sliceBytes} * slices * view.GetLayerCount();
    }
    return bytes;
}

// An estimate: 48 bytes a vertex and 4 an index, without the clusters.
std::uint64_t GetByteSize(const core::MeshView& view) noexcept
{
    std::uint64_t bytes = 0;
    for (const core::MeshLod& lod : view.GetLods())
    {
        bytes += std::uint64_t{lod.m_vertexCount} * 48 + std::uint64_t{lod.m_indexCount} * 4;
    }
    return bytes;
}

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
        : loader(&assetLoader)
    {
    }

    using Material = TrackedAsset<core::MaterialView, TrackedMaterial>;

    core::AssetLoader* loader;
    // Of a Reset, for the next Update.
    std::vector<core::AssetId> releasedMeshes{};
    std::vector<core::AssetId> releasedMaterials{};
    std::vector<core::AssetId> releasedTextures{};
    MaterialParameters parameters;
    TrackedAssets<core::MeshView, RenderMeshInfo> meshes;
    TrackedAssets<core::MaterialView, TrackedMaterial> materials;
    TrackedAssets<core::TextureView, std::monostate> textures;
    std::uint64_t frame = 0;
    std::uint64_t budget = 0; // Bytes that this Update may still announce.
    bool hasAnnouncedBytes = false;

    // Whether this Update may announce that many bytes. The first always may.
    bool Spend(std::uint64_t bytes) noexcept
    {
        if (hasAnnouncedBytes && bytes > budget)
        {
            return false;
        }
        budget -= std::min(bytes, budget);
        hasAnnouncedBytes = true;
        return true;
    }

    // Once the file of a material is there, its textures and its master start to load.
    void RequestDependencies()
    {
        // By index: masters that nobody used before are added at the end, and their turn comes too.
        for (std::size_t i = 0; i < materials.GetAll().size(); ++i)
        {
            Material& material = *materials.GetAll()[i];
            const core::MaterialView* const view = material.handle.Get();
            if (view == nullptr || material.data.areDependenciesRequested)
            {
                continue;
            }
            material.data.areDependenciesRequested = true;
            material.data.isInstance = view->IsInstance();
            if (view->GetParent() == material.id)
            {
                Fail(material, "it is its own parent");
                continue;
            }
            // As used as the material, so that they are never released before it.
            for (const core::MaterialTexture& texture : view->GetTextures())
            {
                material.data.textures.push_back(texture.m_texture);
                textures.Use(*loader, texture.m_texture, material.lastUsedFrame);
            }
            if (view->IsInstance())
            {
                material.data.master = view->GetParent();
                materials.Use(*loader, material.data.master, material.lastUsedFrame);
            }
        }
    }

    // It stays as failed while it is in use, and needs nothing.
    static void Fail(Material& material, std::string_view reason)
    {
        REALITY_LOG(LogScene, Error, "Material {:016x} cannot be used: {}", material.id.m_value, reason);
        material.handle = {};
        material.data.textures.clear();
        material.data.master = {};
    }

    void AnnounceMaterial(Material& material, renderer::SceneAssetUpdates& updates)
    {
        if (material.handle.IsNull())
        {
            return; // Announced or failed.
        }
        // Without its dependencies requested it is still loading, or it has failed: even if it has become ready since
        // RequestDependencies, it waits for the next frame.
        if (!material.data.areDependenciesRequested)
        {
            if (material.handle.GetStatus() == core::AssetLoadStatus::Failed)
            {
                material.handle = {};
            }
            return;
        }
        if (material.data.isInstance && !IsMasterAnnounced(material, updates))
        {
            return;
        }
        const bool isLoading = std::ranges::any_of(material.data.textures, [this](core::AssetId id) {
            const auto* const texture = textures.Find(id);
            return texture != nullptr && !texture->handle.IsNull();
        });
        if (!isLoading)
        {
            Announce(material, updates.loadedMaterials);
            parameters.Resend(material.id);
        }
    }

    // Announces it if it can. If it never will be, the instance fails.
    bool IsMasterAnnounced(Material& instance, renderer::SceneAssetUpdates& updates)
    {
        Material* const master = materials.Find(instance.data.master);
        REALITY_ASSERT(master != nullptr); // Used as much as the instance.
        if (master == nullptr)
        {
            return false;
        }
        if (master->data.isInstance)
        {
            Fail(instance, std::format("its parent {:016x} is another instance and not a master. Cook it again",
                                       master->id.m_value));
            return false;
        }
        AnnounceMaterial(*master, updates);
        if (!master->isAnnounced && master->handle.IsNull())
        {
            Fail(instance, std::format("its parent {:016x} could not be loaded", master->id.m_value));
        }
        return master->isAnnounced;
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
                if (!Spend(GetByteSize(*mesh->handle.Get())))
                {
                    continue;
                }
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
    const auto take = [](std::vector<core::AssetId>& from, std::vector<core::AssetId>& to) {
        to.insert(to.end(), from.begin(), from.end());
        from.clear();
    };
    take(impl.releasedMeshes, updates.releasedMeshes);
    take(impl.releasedMaterials, updates.releasedMaterials);
    take(impl.releasedTextures, updates.releasedTextures);
    impl.meshes.Release(impl.frame, retained, updates.releasedMeshes);
    // A master is used as much as its instances, so it is never released without them, and goes after them.
    impl.materials.ReleaseIf(impl.frame, retained, updates.releasedMaterials,
                             [](const Impl::Material& material) { return material.data.isInstance; });
    impl.materials.Release(impl.frame, retained, updates.releasedMaterials);
    impl.textures.Release(impl.frame, retained, updates.releasedTextures);

    // Textures before materials, which are announced after them or together.
    impl.RequestDependencies();
    impl.budget = static_cast<std::uint64_t>(std::max(CVarUploadBudget.Get(), 0)) << 20;
    impl.hasAnnouncedBytes = false;
    for (auto* const texture : impl.textures.GetAll())
    {
        const core::TextureView* const view = texture->handle.IsNull() ? nullptr : texture->handle.Get();
        if (view != nullptr && !impl.Spend(GetByteSize(*view)))
        {
            continue;
        }
        Announce(*texture, updates.loadedTextures);
    }
    for (Impl::Material* const material : impl.materials.GetAll())
    {
        impl.AnnounceMaterial(*material, updates);
    }
    impl.AnnounceMeshes(updates);
    impl.parameters.TakeChanges(
        [&impl](core::AssetId id) {
            const Impl::Material* const material = impl.materials.Find(id);
            return material != nullptr && material->isAnnounced;
        },
        updates.materialParameters);
}

LoadProgress RenderAssets::GetProgress() const noexcept
{
    LoadProgress progress;
    const auto count = [&progress](const auto& entries) {
        for (const auto* const entry : entries.GetAll())
        {
            ++progress.m_total;
            progress.m_pending += entry->handle.IsNull() ? 0u : 1u;
        }
    };
    count(m_impl->meshes);
    count(m_impl->materials);
    count(m_impl->textures);
    return progress;
}

void RenderAssets::Reset(core::AssetLoader& loader)
{
    Impl& impl = *m_impl;
    const auto all = [](const auto&) { return true; };
    impl.meshes.ReleaseAll(impl.releasedMeshes, all);
    impl.materials.ReleaseAll(impl.releasedMaterials,
                              [](const Impl::Material& material) { return material.data.isInstance; });
    impl.materials.ReleaseAll(impl.releasedMaterials, all);
    impl.textures.ReleaseAll(impl.releasedTextures, all);
    impl.loader = &loader;
}

const RenderMeshInfo* RenderAssets::UseMesh(core::AssetId mesh)
{
    REALITY_ASSERT(mesh.m_value != 0);
    if (mesh.m_value == 0)
    {
        return nullptr;
    }
    const auto& entry = m_impl->meshes.Use(*m_impl->loader, mesh, m_impl->frame);
    return entry.isAnnounced ? &entry.data : nullptr;
}

const RenderMeshInfo* RenderAssets::FindMesh(core::AssetId mesh) const
{
    const auto* const entry = m_impl->meshes.Find(mesh);
    return entry != nullptr && entry->isAnnounced ? &entry->data : nullptr;
}

core::AssetId RenderAssets::UseMaterial(core::AssetId material)
{
    if (material.m_value == 0)
    {
        return {};
    }
    Impl& impl = *m_impl;
    const auto use = [&impl](core::AssetId id) -> const Impl::Material& {
        const Impl::Material& used = impl.materials.Use(*impl.loader, id, impl.frame);
        for (const core::AssetId texture : used.data.textures)
        {
            impl.textures.Use(*impl.loader, texture, impl.frame);
        }
        return used;
    };
    const Impl::Material& entry = use(material);
    if (entry.data.master.m_value != 0)
    {
        use(entry.data.master);
    }
    return entry.isAnnounced ? material : core::AssetId{};
}

MaterialParameters& RenderAssets::GetMaterialParameters() noexcept
{
    return m_impl->parameters;
}

core::AssetId RenderAssets::UseTexture(core::AssetId texture)
{
    if (texture.m_value == 0)
    {
        return {};
    }
    Impl& impl = *m_impl;
    return impl.textures.Use(*impl.loader, texture, impl.frame).isAnnounced ? texture : core::AssetId{};
}

} // namespace reality::engine
