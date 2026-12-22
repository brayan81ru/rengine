#include "UI/UiDrawList.h"

#include "Resources/TextureResources.h"

#include <RealityRenderer/UI/UiProxy.h>

#include <nvrhi/nvrhi.h>

#include <cmath>

namespace reality::renderer
{
namespace
{

bool IsFinite(const glm::vec4& value) noexcept
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z) && std::isfinite(value.w);
}

// Without the texture. The clip is its two corners, as in UiQuadData.
bool IsVisible(const UiQuad& quad, const glm::vec4& clip) noexcept
{
    if (!IsFinite(glm::vec4(quad.rect.position, quad.rect.size)) || !IsFinite(glm::vec4(quad.uv.position, quad.uv.size))
        || !IsFinite(clip) || !IsFinite(quad.color) || !std::isfinite(quad.rotation)
        || !std::isfinite(quad.distanceRange))
    {
        return false;
    }
    if (!(quad.rect.size.x > 0.0f) || !(quad.rect.size.y > 0.0f) || !(quad.color.a > 0.0f))
    {
        return false;
    }
    glm::vec2 min = quad.rect.position;
    glm::vec2 max = quad.rect.position + quad.rect.size;
    if (quad.rotation != 0.0f)
    {
        const glm::vec2 half = quad.rect.size * 0.5f;
        const glm::vec2 center = quad.rect.position + half;
        const float c = std::abs(std::cos(quad.rotation));
        const float s = std::abs(std::sin(quad.rotation));
        const glm::vec2 extent(c * half.x + s * half.y, s * half.x + c * half.y);
        min = center - extent;
        max = center + extent;
    }
    min = glm::max(min, glm::vec2(clip.x, clip.y));
    max = glm::min(max, glm::vec2(clip.z, clip.w));
    return min.x < max.x && min.y < max.y;
}

// Invalid: it cannot be used.
rhi::BindlessTextureIndex FindTexture(const TextureResources& textures, core::AssetId id) noexcept
{
    const GpuTexture* const texture = textures.Find(id);
    return texture != nullptr && texture->texture->getDesc().dimension == nvrhi::TextureDimension::Texture2D
        ? texture->index
        : rhi::BindlessTextureIndex::Invalid;
}

} // namespace

void UiDrawList::Build(const UiProxy& ui, const TextureResources& textures)
{
    m_quads.clear();
    m_batches.clear();
    // A text is a run of quads with the same texture: it is searched once.
    core::AssetId lastId{};
    rhi::BindlessTextureIndex lastTexture = rhi::BindlessTextureIndex::Invalid;
    for (const UiQuad& quad : ui.quads)
    {
        const glm::vec4 clip(quad.clip.position, quad.clip.position + quad.clip.size);
        if (!IsVisible(quad, clip))
        {
            continue;
        }
        if (quad.texture != lastId)
        {
            lastId = quad.texture;
            lastTexture =
                lastId.m_value != 0 ? FindTexture(textures, lastId) : rhi::BindlessTextureIndex::Invalid;
        }
        const bool isPlain = quad.kind == UiQuadKind::Sprite && quad.texture.m_value == 0;
        if (!isPlain && lastTexture == rhi::BindlessTextureIndex::Invalid)
        {
            continue;
        }

        if (m_batches.empty() || m_batches.back().kind != quad.kind)
        {
            m_batches.push_back({quad.kind, static_cast<std::uint32_t>(m_quads.size()), 0});
        }
        ++m_batches.back().quadCount;
        UiQuadData& data = m_quads.emplace_back();
        data.rect = glm::vec4(quad.rect.position, quad.rect.size);
        data.uv = glm::vec4(quad.uv.position, quad.uv.size);
        data.clip = clip;
        data.color = quad.color;
        data.rotation = quad.rotation;
        data.texture = static_cast<std::uint32_t>(lastTexture);
        data.distanceRange = quad.distanceRange;
        data.filter = static_cast<std::uint32_t>(quad.filter);
    }
}

} // namespace reality::renderer
