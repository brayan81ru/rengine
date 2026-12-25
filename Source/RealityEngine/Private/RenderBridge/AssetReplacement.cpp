#include "AssetReplacement.h"

#include "RenderAssetsState.h"

#include <RealityRenderer/Scene/SceneAssetUpdates.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace reality::engine
{
namespace
{

using Material = RenderAssetsState::Material;

template <class Entries, class Load>
void ReloadEntries(Entries& entries, const std::vector<std::uint64_t>& changed, bool hasDependents, const Load& load)
{
    for (auto* const entry : entries.GetAll())
    {
        const bool isChanged = std::ranges::binary_search(changed, entry->id.m_value);
        // A failed asset that others depend on is announced with them once it can be.
        const bool isRepaired = hasDependents && isChanged && entry->handle.IsNull();
        if (entry->isAnnounced || !entry->next.IsNull() || isRepaired)
        {
            // What was pending may be a load of the previous loader, which is going to be cancelled.
            if (isChanged || !entry->next.IsNull())
            {
                entry->next = load(entry->id);
            }
        }
        else
        {
            entry->handle = load(entry->id);
            entry->data = {};
        }
    }
}

// Drops a file that could not be loaded. false while it is loading.
template <class Entry>
bool IsLoaded(Entry& entry)
{
    if (entry.next.IsNull())
    {
        return true;
    }
    const core::AssetLoadStatus status = entry.next.GetStatus();
    if (status == core::AssetLoadStatus::Failed)
    {
        entry.next = {};
    }
    return status != core::AssetLoadStatus::Pending;
}

bool WillBeInstance(const Material& material)
{
    const core::MaterialView* const view = material.next.IsNull() ? nullptr : material.next.Get();
    return view != nullptr ? view->IsInstance() : material.data.isInstance;
}

// Asks for what the new file of a material needs. false while that is not there.
bool IsMaterialReady(RenderAssetsState& state, Material& material)
{
    if (!IsLoaded(material))
    {
        return false;
    }
    if (material.next.IsNull())
    {
        return true;
    }
    const core::MaterialView& view = *material.next.Get();
    const auto drop = [&material](const char* reason) {
        REALITY_LOG(LogScene, Error, "Material {:016x} is not replaced: {}", material.id.m_value, reason);
        material.next = {};
        return true;
    };
    if (view.GetParent() == material.id)
    {
        return drop("it is its own parent");
    }
    bool isReady = true;
    for (const core::MaterialTexture& texture : view.GetTextures())
    {
        isReady = state.UseTextureEntry(texture.m_texture, material.lastUsedFrame, material.isOnlyOfViews).handle.IsNull()
            && isReady;
    }
    if (view.IsInstance())
    {
        const Material& parent =
            state.UseMaterialEntry(view.GetParent(), material.lastUsedFrame, material.isOnlyOfViews);
        if (!parent.isAnnounced)
        {
            return parent.handle.IsNull() ? drop("its parent could not be loaded") : false;
        }
        if (WillBeInstance(parent))
        {
            return drop("its parent is an instance and not a master");
        }
    }
    return isReady;
}

// Those announced that have a new file, or use a new texture, or are instances of one of those.
void MarkReplaced(RenderAssetsState& state)
{
    for (Material* const material : state.materials.GetAll())
    {
        material->data.isReplaced = material->isAnnounced
            && (!material->next.IsNull() || std::ranges::any_of(material->data.textures, [&state](core::AssetId id) {
                   const auto* const texture = state.textures.Find(id);
                   return texture != nullptr && !texture->next.IsNull();
               }));
    }
    for (Material* const material : state.materials.GetAll())
    {
        if (material->isAnnounced && material->data.isInstance)
        {
            const Material* const master = state.materials.Find(material->data.master);
            material->data.isReplaced = material->data.isReplaced || (master != nullptr && master->data.isReplaced);
        }
    }
}

} // namespace

void AssetReplacement::Reload(RenderAssetsState& state, core::AssetLoader& loader,
                              std::span<const core::AssetId> changed)
{
    state.loader = &loader;
    std::vector<std::uint64_t> ids;
    ids.reserve(changed.size());
    for (const core::AssetId id : changed)
    {
        ids.push_back(id.m_value);
    }
    std::ranges::sort(ids);

    ReloadEntries(state.meshes, ids, false,
                  [&loader](core::AssetId id) { return loader.Load<core::MeshView>(id); });
    ReloadEntries(state.textures, ids, true,
                  [&loader](core::AssetId id) { return loader.Load<core::TextureView>(id); });
    for (Material* const material : state.materials.GetAll())
    {
        // A draft stays whatever has been cooked.
        if (state.drafts.contains(material->id.m_value))
        {
            continue;
        }
        const bool isChanged = std::ranges::binary_search(ids, material->id.m_value);
        if (material->isAnnounced)
        {
            if (isChanged || !material->next.IsNull())
            {
                material->next = loader.Load<core::MaterialView>(material->id);
            }
        }
        else
        {
            material->handle = loader.Load<core::MaterialView>(material->id);
            material->data = {};
        }
    }
    state.hasReplacements = true;
}

void AssetReplacement::Replace(RenderAssetsState& state, core::AssetId material,
                               core::AssetHandle<core::MaterialView> file)
{
    Material* const entry = state.materials.Find(material);
    if (entry == nullptr)
    {
        return;
    }
    if (entry->isAnnounced)
    {
        entry->next = std::move(file);
        state.hasReplacements = true;
    }
    else
    {
        entry->handle = std::move(file);
        entry->data = {};
    }
}

void AssetReplacement::Apply(RenderAssetsState& state, renderer::SceneAssetUpdates& updates)
{
    if (!state.hasReplacements)
    {
        return;
    }
    bool isReady = true;
    for (auto* const texture : state.textures.GetAll())
    {
        isReady = IsLoaded(*texture) && isReady;
    }
    for (auto* const mesh : state.meshes.GetAll())
    {
        isReady = IsLoaded(*mesh) && isReady;
    }
    // By index: a new parent is added at the end.
    for (std::size_t i = 0; i < state.materials.GetAll().size(); ++i)
    {
        isReady = IsMaterialReady(state, *state.materials.GetAll()[i]) && isReady;
    }
    if (!isReady)
    {
        return;
    }
    state.hasReplacements = false;

    MarkReplaced(state); // Before the textures lose their next.
    for (auto* const texture : state.textures.GetAll())
    {
        if (texture->next.IsNull())
        {
            continue;
        }
        if (texture->isAnnounced)
        {
            updates.releasedTextures.push_back(texture->id);
        }
        updates.loadedTextures.push_back(std::exchange(texture->next, {}));
        texture->isAnnounced = true;
    }
    SwapMaterials(state, updates);
    for (auto* const mesh : state.meshes.GetAll())
    {
        if (mesh->next.IsNull())
        {
            continue;
        }
        if (mesh->isAnnounced)
        {
            updates.releasedMeshes.push_back(mesh->id);
        }
        RenderAssetsState::CopyMeshInfo(*mesh->next.Get(), mesh->data);
        updates.loadedMeshes.push_back(std::exchange(mesh->next, {}));
        mesh->isAnnounced = true;
    }
}

void AssetReplacement::SwapMaterials(RenderAssetsState& state, renderer::SceneAssetUpdates& updates)
{
    const auto forEach = [&state](bool isInstance, const auto& action) {
        for (Material* const material : state.materials.GetAll())
        {
            if (material->data.isReplaced && material->data.isInstance == isInstance)
            {
                action(*material);
            }
        }
    };
    const auto release = [&updates](Material& material) { updates.releasedMaterials.push_back(material.id); };
    forEach(true, release);
    forEach(false, release);

    for (Material* const material : state.materials.GetAll())
    {
        if (material->next.IsNull())
        {
            continue;
        }
        const core::MaterialView& view = *material->next.Get();
        material->data.textures.clear();
        for (const core::MaterialTexture& texture : view.GetTextures())
        {
            material->data.textures.push_back(texture.m_texture);
        }
        material->data.isInstance = view.IsInstance();
        material->data.master = view.IsInstance() ? view.GetParent() : core::AssetId{};
        material->data.file = std::exchange(material->next, {});
    }

    const auto load = [&state, &updates](Material& material) {
        updates.loadedMaterials.push_back(material.data.file);
        state.parameters.Resend(material.id);
    };
    forEach(false, load);
    forEach(true, [&state, &load](Material& material) {
        const Material* const master = state.materials.Find(material.data.master);
        if (master == nullptr || !master->isAnnounced || master->data.isInstance)
        {
            material.isAnnounced = false;
            RenderAssetsState::Fail(material, "its parent is not a master any more");
            return;
        }
        load(material);
    });
}

} // namespace reality::engine
