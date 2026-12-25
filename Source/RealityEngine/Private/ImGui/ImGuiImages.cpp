#include <RealityEngine/ImGui/ImGuiImages.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

namespace reality::engine
{
namespace
{

std::size_t ToSlot(renderer::ImGuiTextureId id) noexcept
{
    return static_cast<std::uint32_t>(id) - renderer::kFirstExternalImGuiTexture;
}

} // namespace

renderer::ImGuiTextureId ImGuiImages::Add(core::AssetId asset)
{
    REALITY_ASSERT(m_slots.size() < renderer::kFirstExternalImGuiTexture); // As many as in the other range.
    const auto id = static_cast<renderer::ImGuiTextureId>(renderer::kFirstExternalImGuiTexture
                                                          + static_cast<std::uint32_t>(m_slots.size()));
    m_slots.push_back({.asset = asset});
    return id;
}

renderer::ImGuiTextureId ImGuiImages::Reserve()
{
    return Add(core::AssetId{});
}

renderer::ImGuiTextureId ImGuiImages::GetAsset(core::AssetId asset)
{
    if (asset == core::AssetId{})
    {
        return renderer::ImGuiTextureId::Invalid;
    }
    const auto found = m_assetIds.find(asset.m_value);
    if (found != m_assetIds.end())
    {
        return found->second;
    }
    const renderer::ImGuiTextureId id = Add(asset);
    m_assetIds.emplace(asset.m_value, id);
    return id;
}

renderer::ImGuiTextureId ImGuiImages::Create(std::uint32_t width, std::uint32_t height, std::vector<std::byte> pixels)
{
    const bool isValid = width != 0 && height != 0 && pixels.size() == std::size_t{width} * height * 4;
    REALITY_ASSERT(isValid);
    if (!isValid)
    {
        return renderer::ImGuiTextureId::Invalid;
    }
    const renderer::ImGuiTextureId id = ReserveTexture();
    m_updates.push_back({.id = id, .width = width, .height = height, .pixels = std::move(pixels)});
    return id;
}

void ImGuiImages::Release(renderer::ImGuiTextureId id)
{
    if (id == renderer::ImGuiTextureId::Invalid)
    {
        return;
    }
    REALITY_ASSERT(IsTexture(static_cast<std::uint32_t>(id)));
    // One that has not been given yet never will be.
    if (std::erase_if(m_updates, [id](const renderer::ImGuiTextureUpdate& update) { return update.id == id; }) == 0)
    {
        m_updates.emplace_back().id = id;
    }
}

renderer::ImGuiTextureId ImGuiImages::ReserveTexture()
{
    REALITY_ASSERT(m_nextTexture < renderer::kFirstExternalImGuiTexture);
    return static_cast<renderer::ImGuiTextureId>(m_nextTexture++);
}

void ImGuiImages::CollectTextures(renderer::ImGuiProxy& proxy)
{
    std::ranges::move(m_updates, std::back_inserter(proxy.textures));
    m_updates.clear();
}

void ImGuiImages::CollectAssets(renderer::ImGuiProxy& proxy)
{
    proxy.assets.clear();
    for (const renderer::ImGuiDraw& draw : proxy.draws)
    {
        if (!renderer::IsExternal(draw.texture) || ToSlot(draw.texture) >= m_slots.size())
        {
            continue;
        }
        Slot& slot = m_slots[ToSlot(draw.texture)];
        if (slot.asset != core::AssetId{} && !slot.isCollected)
        {
            slot.isCollected = true;
            proxy.assets.push_back({.id = draw.texture, .asset = slot.asset});
        }
    }
    for (const renderer::ImGuiAssetImage& image : proxy.assets)
    {
        m_slots[ToSlot(image.id)].isCollected = false;
    }
}

} // namespace reality::engine
