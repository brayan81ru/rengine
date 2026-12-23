#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityRenderer/ImGui/ImGuiTextureId.h>

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace reality::renderer
{
struct ImGuiProxy;
}

namespace reality::engine
{

// The ids with which Dear ImGui draws images of the engine: textures of the render graph and of assets.
//
//   const auto id = imgui.GetImages().Reserve();                        // Once, such as for a viewport.
//   ImGui::Image(static_cast<ImTextureID>(id), size);
//   ImGui::Image(static_cast<ImTextureID>(imgui.GetImages().GetAsset(asset)), size);
//
// The Game Thread knows only ids. What each one is comes with renderer::ImGuiRenderer::AddPass, where there is an
// example: a reserved id goes to the Render Thread in the proxy of the application, and those of the assets that are
// drawn, in ImGuiProxy::assets.
//
// This loads nothing: a texture is seen while something keeps it loaded, see RenderAssets, and until then there is a hole.
//
// Ids are not reused, so they are valid as long as the session, also those of assets that have been released.
//
// Ownership: ImGuiSession. Threads: the Game Thread.
class ImGuiImages
{
public:
    ImGuiImages() = default;

    ImGuiImages(const ImGuiImages&) = delete;
    ImGuiImages& operator=(const ImGuiImages&) = delete;

    // A new id, for what the application registers in each frame.
    [[nodiscard]] renderer::ImGuiTextureId Reserve();

    // The id of a texture asset, always the same one. Invalid, which draws nothing, if asset is zero.
    [[nodiscard]] renderer::ImGuiTextureId GetAsset(core::AssetId asset);

    // For ImGuiSession: fills proxy.assets with those of its draws.
    void CollectAssets(renderer::ImGuiProxy& proxy);

private:
    struct Slot
    {
        core::AssetId asset; // Zero if the id was reserved.
        bool isCollected = false; // Only during CollectAssets.
    };

    renderer::ImGuiTextureId Add(core::AssetId asset);

    std::vector<Slot> m_slots; // By id, from kFirstExternalImGuiTexture.
    std::unordered_map<std::uint64_t, renderer::ImGuiTextureId> m_assetIds; // By the value of the asset.
};

} // namespace reality::engine
