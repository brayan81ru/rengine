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

    Mesh& UseMeshEntry(core::AssetId id, std::uint64_t usedFrame)
    {
        return meshes.Use(id, usedFrame, [this, id] { return loader->Load<core::MeshView>(id); });
    }

    Texture& UseTextureEntry(core::AssetId id, std::uint64_t usedFrame)
    {
        return textures.Use(id, usedFrame, [this, id] { return loader->Load<core::TextureView>(id); });
    }

    // Of its draft, if it has one.
    Material& UseMaterialEntry(core::AssetId id, std::uint64_t usedFrame)
    {
        return materials.Use(id, usedFrame, [this, id] {
            const auto draft = drafts.find(id.m_value);
            return draft != drafts.end() ? draft->second : loader->Load<core::MaterialView>(id);
        });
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
        for (const core::MeshMaterialSlot& slot : view.GetMaterialSlots())
        {
            info.materials.push_back(slot.m_material);
        }
    }
};

} // namespace reality::engine
