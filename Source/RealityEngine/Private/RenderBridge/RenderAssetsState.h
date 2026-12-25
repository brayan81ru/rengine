#pragma once

#include "Scene/SceneLog.h"
#include "TrackedAssets.h"
#include "TrackedMaterial.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Log/Log.h>
#include <RealityEngine/RenderBridge/MaterialParameters.h>
#include <RealityEngine/RenderBridge/RenderMeshInfo.h>

#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <variant>

namespace reality::engine
{

// What RenderAssets tracks, shared with AssetReplacement.
//
// Ownership: RenderAssets. Threads: the Game Thread.
struct RenderAssetsState
{
    using Mesh = TrackedAsset<core::MeshView, RenderMeshInfo>;
    using Material = TrackedAsset<core::MaterialView, TrackedMaterial>;
    using Texture = TrackedAsset<core::TextureView, std::monostate>;

    explicit RenderAssetsState(core::AssetLoader& assetLoader) noexcept
        : loader(&assetLoader)
    {
    }

    core::AssetLoader* loader = nullptr;
    MaterialParameters parameters{};
    TrackedAssets<core::MeshView, RenderMeshInfo> meshes{};
    TrackedAssets<core::MaterialView, TrackedMaterial> materials{};
    TrackedAssets<core::TextureView, std::monostate> textures{};
    std::unordered_map<std::uint64_t, core::AssetHandle<core::MaterialView>> drafts{}; // By id.
    std::uint64_t frame = 0;
    bool hasReplacements = false; // Some entry may have a next.
    std::uint64_t viewNumber = 0; // Of the last BeginView.
    bool isInView = false; // Between BeginView and EndView.

    // isOfView: a use of a view, or of something that only views use.
    template <class Entry>
    Entry& Mark(Entry& entry, bool isOfView) const noexcept
    {
        entry.isOnlyOfViews = entry.isOnlyOfViews && isOfView;
        if (isInView)
        {
            entry.lastView = viewNumber;
        }
        return entry;
    }

    Mesh& UseMeshEntry(core::AssetId id, std::uint64_t usedFrame, bool isOfView)
    {
        return Mark(meshes.Use(id, usedFrame, [this, id] { return loader->Load<core::MeshView>(id); }), isOfView);
    }

    Texture& UseTextureEntry(core::AssetId id, std::uint64_t usedFrame, bool isOfView)
    {
        return Mark(textures.Use(id, usedFrame, [this, id] { return loader->Load<core::TextureView>(id); }), isOfView);
    }

    // Of its draft, if it has one.
    Material& UseMaterialEntry(core::AssetId id, std::uint64_t usedFrame, bool isOfView)
    {
        const auto load = [this, id] {
            const auto draft = drafts.find(id.m_value);
            return draft != drafts.end() ? draft->second : loader->Load<core::MaterialView>(id);
        };
        return Mark(materials.Use(id, usedFrame, load), isOfView);
    }

    // It stays as failed while it is in use, and needs nothing.
    static void Fail(Material& material, std::string_view reason)
    {
        REALITY_LOG(LogScene, Error, "Material {:016x} cannot be used: {}", material.id.m_value, reason);
        material.handle = {};
        material.data.file = {};
        material.data.textures.clear();
        material.data.master = {};
    }

    static void CopyMeshInfo(const core::MeshView& view, RenderMeshInfo& info)
    {
        const core::MeshInfo& mesh = view.GetInfo();
        info.bounds = core::Aabb(glm::vec3(mesh.m_boundsMin[0], mesh.m_boundsMin[1], mesh.m_boundsMin[2]),
                                 glm::vec3(mesh.m_boundsMax[0], mesh.m_boundsMax[1], mesh.m_boundsMax[2]));
        info.materials.clear();
        info.slotNames.clear();
        for (const core::MeshMaterialSlot& slot : view.GetMaterialSlots())
        {
            info.materials.push_back(slot.m_material);
            info.slotNames.emplace_back(view.GetString(slot.m_name));
        }
    }
};

} // namespace reality::engine
