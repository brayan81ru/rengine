#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/TextureView.h>

#include <imgui.h>

#include <filesystem>
#include <memory>

namespace reality::core
{
class AssetLoader;
class LooseAssetSource;
class ThreadPool;
}

namespace reality::engine
{
class ImGuiImages;
class RenderAssets;
}

namespace reality::renderer
{
struct SceneAssetUpdates;
}

namespace reality::editorapp
{

// The logos and the splash of the editor, cooked to DDS in the folder Branding next to the executable. Its textures
// reach the renderer as those of a scene do.
//
// Ownership: the application. The ThreadPool and the ImGuiImages must outlive it, and it must outlive the proxies that
// it fills. Threads: the Game Thread.
class BrandingAssets
{
public:
    struct Image
    {
        ImTextureID id = 0; // 0: there is none.
        float aspect = 1.0f; // Width over height.
    };

    // It waits for the files, which are small. nullptr, with the reason logged, if the folder has no cooked assets.
    static std::unique_ptr<BrandingAssets> Create(const std::filesystem::path& directory, core::ThreadPool& workers,
                                                  engine::ImGuiImages& images);
    ~BrandingAssets();

    BrandingAssets(const BrandingAssets&) = delete;
    BrandingAssets& operator=(const BrandingAssets&) = delete;

    // Once per frame: adds what the renderer has to do to updates.
    void Update(renderer::SceneAssetUpdates& updates);

    const Image& GetLogoHorizontal() const noexcept { return m_logoHorizontal.image; }
    const Image& GetLogoVertical() const noexcept { return m_logoVertical.image; }
    const Image& GetSplash() const noexcept { return m_splash.image; }

private:
    struct Entry
    {
        core::AssetHandle<core::TextureView> handle{};
        Image image{};
    };

    BrandingAssets() noexcept;
    void Load(Entry& entry, const char* path, engine::ImGuiImages& images);

    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<core::LooseAssetSource> m_source;
    std::unique_ptr<core::AssetLoader> m_loader;
    std::unique_ptr<engine::RenderAssets> m_assets;
    Entry m_logoHorizontal;
    Entry m_logoVertical;
    Entry m_splash;
};

} // namespace reality::editorapp
