#include "BrandingAssets.h"

#include "EditorLog.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Log/Log.h>
#include <RealityEngine/ImGui/ImGuiImages.h>
#include <RealityEngine/RenderBridge/RenderAssets.h>

namespace reality::editorapp
{

BrandingAssets::BrandingAssets() noexcept = default;

BrandingAssets::~BrandingAssets() = default;

std::unique_ptr<BrandingAssets> BrandingAssets::Create(const std::filesystem::path& directory,
                                                       core::ThreadPool& workers, engine::ImGuiImages& images)
{
    core::AssetLoadError error = core::AssetLoadError::None;
    std::unique_ptr<BrandingAssets> branding(new BrandingAssets());
    branding->m_source = core::LooseAssetSource::Open(directory, error);
    if (!branding->m_source)
    {
        REALITY_LOG(LogEditorApp, Warning, "There is no cooked branding: no logos nor splash");
        return nullptr;
    }
    branding->m_loader = std::make_unique<core::AssetLoader>(*branding->m_source, workers);
    branding->m_assets = std::make_unique<engine::RenderAssets>(*branding->m_loader);
    branding->Load(branding->m_logoHorizontal, "LogoHorizontal.dds", images);
    branding->Load(branding->m_logoVertical, "LogoVertical.dds", images);
    branding->Load(branding->m_splash, "SplashImage.dds", images);
    return branding;
}

void BrandingAssets::Load(Entry& entry, const char* path, engine::ImGuiImages& images)
{
    const core::AssetId id = core::AssetId::FromPath(path);
    entry.handle = m_loader->Load<core::TextureView>(id);
    m_loader->Wait(entry.handle);
    if (const core::TextureView* texture = entry.handle.Get())
    {
        entry.image = {static_cast<ImTextureID>(images.GetAsset(id)),
                       static_cast<float>(texture->GetWidth()) / static_cast<float>(texture->GetHeight())};
    }
}

void BrandingAssets::Update(renderer::SceneAssetUpdates& updates)
{
    m_assets->Update(updates);
    for (const Entry* entry : {&m_logoHorizontal, &m_logoVertical, &m_splash})
    {
        if (entry->image.id != 0)
        {
            static_cast<void>(m_assets->UseTexture(entry->handle.GetId()));
        }
    }
}

} // namespace reality::editorapp
