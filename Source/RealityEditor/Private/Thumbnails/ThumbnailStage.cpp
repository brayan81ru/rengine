#include <RealityEditor/Thumbnails/ThumbnailStage.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/FontView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityEditor/Preview/PreviewStage.h>
#include <RealityEditor/Preview/PreviewViewport.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Texture/TextureFacts.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEngine/Application/OffscreenViewProxy.h>
#include <RealityEngine/RenderBridge/RenderMeshInfo.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityRenderer/UI/TextLayout.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

namespace reality::editor
{
namespace
{

core::CVar<std::string> CVarFontText("sys.Editor.Thumbnails.FontText", "Aa", "Text of the thumbnails of the fonts.");

constexpr float kTextShare = 0.8f; // Of the side of a thumbnail of a font.
constexpr float kBackground = 0.022f; // Linear: the plain color behind the text of a font.
// Of the distance of PreviewViewport::FrameAsset: a tile is small, so the asset fills it as in the previous editor.
constexpr double kCloser = 0.65;
constexpr float kPoint = 0.001f; // Meters: half the side of a mesh whose bounds are not known.

struct Loaded
{
    bool isFailed = false;
    bool isThere = false;
};

Loaded StateOf(const engine::LoadProgress& progress) noexcept
{
    return {.isFailed = progress.m_failed > 0, .isThere = progress.m_pending == 0 && progress.m_failed == 0};
}

} // namespace

struct ThumbnailStage::Impl
{
    core::AssetId asset{};
    core::AssetType type = core::AssetType::Unknown;
    std::optional<PreviewStage> preview{}; // Of a material or a mesh. A new one for each asset.
    EditorCamera camera{};
    core::AssetHandle<core::TextureView> texture{};
    std::optional<TextureFacts> facts{};
    core::AssetHandle<core::FontView> font{};
    std::string text{};
    bool hasBounds = false;

    ThumbnailStageStatus ExtractScene(SceneSession& session, std::uint32_t size, engine::OffscreenViewProxy& view);
    ThumbnailStageStatus ExtractTexture(SceneSession& session, std::uint32_t size, engine::OffscreenViewProxy& view);
    ThumbnailStageStatus ExtractFont(SceneSession& session, std::uint32_t size, engine::OffscreenViewProxy& view);
};

ThumbnailStage::ThumbnailStage()
    : m_impl(std::make_unique<Impl>())
{
}

ThumbnailStage::~ThumbnailStage() = default;

bool ThumbnailStage::CanShow(core::AssetType type) noexcept
{
    return type == core::AssetType::Material || type == core::AssetType::Mesh || type == core::AssetType::Texture
        || type == core::AssetType::Font;
}

void ThumbnailStage::Show(core::AssetId asset, core::AssetType type)
{
    REALITY_ASSERT(CanShow(type));
    Clear();
    m_impl->asset = asset;
    m_impl->type = type;
}

void ThumbnailStage::Clear()
{
    m_impl = std::make_unique<Impl>(); // A PreviewStage is neither copied nor moved.
}

ThumbnailStageStatus ThumbnailStage::Extract(SceneSession& session, std::uint32_t size,
                                             engine::OffscreenViewProxy& view)
{
    switch (m_impl->type)
    {
    case core::AssetType::Material:
    case core::AssetType::Mesh: return m_impl->ExtractScene(session, size, view);
    case core::AssetType::Texture: return m_impl->ExtractTexture(session, size, view);
    case core::AssetType::Font: return m_impl->ExtractFont(session, size, view);
    default: return ThumbnailStageStatus::Empty;
    }
}

ThumbnailStageStatus ThumbnailStage::Impl::ExtractScene(SceneSession& session, std::uint32_t size,
                                                        engine::OffscreenViewProxy& view)
{
    const bool isMesh = type == core::AssetType::Mesh;
    const engine::RenderMeshInfo* const mesh = isMesh && !hasBounds ? session.FindMesh(asset) : nullptr;
    const bool isNew = !preview.has_value();
    if (isNew)
    {
        preview.emplace();
    }
    if (isNew || mesh != nullptr)
    {
        if (isMesh)
        {
            // A point until the mesh is there.
            const bool isKnown = mesh != nullptr && !mesh->bounds.IsEmpty();
            preview->ShowMesh(asset, isKnown ? mesh->bounds : core::Aabb(glm::vec3(-kPoint), glm::vec3(kPoint)));
            hasBounds = isKnown;
        }
        else
        {
            preview->ShowMaterial(asset);
        }
        camera.SetOptics(preview->GetOptics());
        PreviewViewport::FrameAsset(camera, preview->GetBounds());
        camera.Focus(camera.GetPivot(), camera.GetDistance() * kCloser);
    }
    preview->Update();
    view.m_extent = {size, size};
    const Loaded state =
        StateOf(session.ExtractOffscreen(preview->GetWorld(), camera, view.m_extent, view.m_scene));
    if (state.isFailed)
    {
        return ThumbnailStageStatus::Failed;
    }
    view.m_isComplete = state.isThere && (!isMesh || hasBounds);
    return view.m_isComplete ? ThumbnailStageStatus::Complete : ThumbnailStageStatus::Loading;
}

ThumbnailStageStatus ThumbnailStage::Impl::ExtractTexture(SceneSession& session, std::uint32_t size,
                                                          engine::OffscreenViewProxy& view)
{
    view.m_extent = {size, size};
    if (!facts)
    {
        if (texture.IsNull())
        {
            texture = session.GetLoader().Load<core::TextureView>(asset);
        }
        const core::TextureView* const file = texture.Get();
        if (file == nullptr)
        {
            return texture.GetStatus() == core::AssetLoadStatus::Failed ? ThumbnailStageStatus::Failed
                                                                        : ThumbnailStageStatus::Loading;
        }
        if (file->IsCube() || file->Is3D() || file->GetLayerCount() != 1)
        {
            return ThumbnailStageStatus::Failed;
        }
        facts = TextureFacts::Read(*file);
        texture = {}; // The file is not needed any more.
    }

    // The whole texture, with its aspect.
    const float width = static_cast<float>(facts->m_width);
    const float height = static_cast<float>(facts->m_height);
    const float largest = std::max(width, height);
    const float scale = static_cast<float>(size) / largest;
    const auto side = [](float value) {
        return static_cast<std::uint32_t>(std::max(std::round(value), 1.0f));
    };
    view.m_extent = {side(width * scale), side(height * scale)};
    const Loaded state = StateOf(session.GetExtractor().UseViewTexture(asset));
    if (state.isFailed)
    {
        return ThumbnailStageStatus::Failed;
    }
    renderer::TexturePreviewProxy& proxy = view.m_texture.emplace();
    proxy.texture = asset;
    // The mip closest to the size of the image, so that it does not alias.
    const float mip = std::floor(std::log2(std::max(largest / static_cast<float>(size), 1.0f)));
    proxy.mip = std::min(static_cast<std::uint32_t>(mip), facts->m_mipCount - 1);
    // BC5 is what the cooker writes for normal maps.
    proxy.channel = facts->m_format == core::DxgiFormat::Bc5Unorm ? renderer::TexturePreviewChannel::Normal
                                                                  : renderer::TexturePreviewChannel::Rgba;
    proxy.size = glm::vec2(static_cast<float>(view.m_extent.width), static_cast<float>(view.m_extent.height));
    proxy.isLinearFiltered = largest >= static_cast<float>(size); // A tiny one is seen texel by texel.
    view.m_isComplete = state.isThere;
    return state.isThere ? ThumbnailStageStatus::Complete : ThumbnailStageStatus::Loading;
}

ThumbnailStageStatus ThumbnailStage::Impl::ExtractFont(SceneSession& session, std::uint32_t size,
                                                       engine::OffscreenViewProxy& view)
{
    view.m_extent = {size, size};
    if (font.IsNull())
    {
        font = session.GetLoader().Load<core::FontView>(asset);
        text = CVarFontText.Get();
    }
    const core::FontView* const face = font.Get();
    if (face == nullptr)
    {
        return font.GetStatus() == core::AssetLoadStatus::Failed ? ThumbnailStageStatus::Failed
                                                                 : ThumbnailStageStatus::Loading;
    }
    const Loaded state = StateOf(session.GetExtractor().UseViewTexture(face->GetInfo().m_atlas));
    if (state.isFailed)
    {
        return ThumbnailStageStatus::Failed;
    }
    const float side = static_cast<float>(size);
    view.m_scene.ui.quads.push_back(
        {.rect = {glm::vec2(0.0f), glm::vec2(side)}, .color = glm::vec4(glm::vec3(kBackground), 1.0f)});
    if (!state.isThere)
    {
        return ThumbnailStageStatus::Loading;
    }
    renderer::TextStyle style{.size = side * 0.5f};
    const glm::vec2 measured = renderer::TextLayout::Measure(*face, text, style).size;
    const float largest = std::max(measured.x, measured.y);
    if (largest > 0.0f)
    {
        style.size *= side * kTextShare / largest;
        const glm::vec2 extent = renderer::TextLayout::Measure(*face, text, style).size;
        renderer::TextLayout::Append(*face, text, (glm::vec2(side) - extent) * 0.5f, style, view.m_scene.ui);
    }
    view.m_isComplete = true;
    return ThumbnailStageStatus::Complete;
}

} // namespace reality::editor
