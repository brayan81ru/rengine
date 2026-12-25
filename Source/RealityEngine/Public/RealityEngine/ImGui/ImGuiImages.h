#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityRenderer/ImGui/ImGuiTextureId.h>
#include <RealityRenderer/ImGui/ImGuiTextureUpdate.h>

#include <cstddef>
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
// Images whose pixels are in memory, such as a thumbnail, are given to the GPU with Create and live until Release.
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

    // Gives an image to the GPU with this frame, so it can be drawn already. pixels: as ImGuiTextureUpdate::pixels. Invalid,
    // which draws nothing, if the size is zero or is not the one of pixels (asserted).
    [[nodiscard]] renderer::ImGuiTextureId Create(std::uint32_t width, std::uint32_t height,
                                                  std::vector<std::byte> pixels);

    // Of Create, once. What draws it in this same frame leaves a hole. Invalid: nothing to do.
    void Release(renderer::ImGuiTextureId id);

    // For ImGuiSession: a new id of the range of ImGuiTextureUpdate, for a texture of Dear ImGui.
    [[nodiscard]] renderer::ImGuiTextureId ReserveTexture();

    // For ImGuiSession: whether the id is one of ReserveTexture or Create, also if it has been released.
    bool IsTexture(std::uint64_t id) const noexcept { return id != 0 && id < m_nextTexture; }

    // For ImGuiSession: adds to proxy.textures what Create and Release did since the previous call.
    void CollectTextures(renderer::ImGuiProxy& proxy);

    // For ImGuiSession: fills proxy.assets with those of its draws.
    void CollectAssets(renderer::ImGuiProxy& proxy);

private:
    struct Slot
    {
        core::AssetId asset; // Zero if the id was reserved.
        bool isCollected = false; // Only during CollectAssets.
    };

    renderer::ImGuiTextureId Add(core::AssetId asset);

    std::uint32_t m_nextTexture = 1; // Below kFirstExternalImGuiTexture.
    std::vector<renderer::ImGuiTextureUpdate> m_updates; // Of CollectTextures.
    std::vector<Slot> m_slots; // By id, from kFirstExternalImGuiTexture.
    std::unordered_map<std::uint64_t, renderer::ImGuiTextureId> m_assetIds; // By the value of the asset.
};

} // namespace reality::engine
