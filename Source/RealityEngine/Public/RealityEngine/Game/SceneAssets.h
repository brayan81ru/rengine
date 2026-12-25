#pragma once

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/PrefabLibrary.h>

#include <filesystem>
#include <memory>
#include <optional>

namespace reality::core
{
class AssetLoader;
class LooseAssetSource;
class ThreadPool;
}

namespace reality::engine
{

// What the scenes of a program share: the cooked assets, the types, the prefabs and the SceneExtractor. One for each renderer:
// the Play mode uses the one of the editor, so that both worlds are drawn with the same resources of the GPU.
//
// Ownership: the application. The ThreadPool must outlive it, and it must outlive the GameScenes and the proxies that its
// extractor fills. Its address, and those of what the getters give, never change.
// Threads: the Game Thread.
class SceneAssets
{
public:
    // cookedDirectory: with Assets.rmanifest (core::GameContent::m_cookedDirectory). nullptr, with the reason logged, if it
    // cannot be read.
    static std::unique_ptr<SceneAssets> Create(const std::filesystem::path& cookedDirectory, core::ThreadPool& workers);
    ~SceneAssets();

    SceneAssets(const SceneAssets&) = delete;
    SceneAssets& operator=(const SceneAssets&) = delete;

    // The assets of another directory from now on, such as after cooking them again. The prefabs are forgotten: whoever has a
    // World requests its own again. The previous loader is destroyed, so nobody may keep GetLoader. false, with the reason
    // logged, and nothing changes, if they cannot be read.
    bool Reload(const std::filesystem::path& cookedDirectory);

    void Update() { m_prefabs->Update(); } // Once per frame, before the scenes.

    core::AssetLoader& GetLoader() noexcept { return *m_loader; } // Valid until Reload.
    const core::TypeRegistry& GetTypes() const noexcept { return m_types; } // Frozen.
    const ComponentRegistry& GetComponents() const noexcept { return m_components; }
    PrefabLibrary& GetPrefabs() noexcept { return *m_prefabs; }
    SceneExtractor& GetExtractor() noexcept { return m_extractor; }

private:
    SceneAssets(std::unique_ptr<core::LooseAssetSource> source, core::ThreadPool& workers);

    core::ThreadPool& m_workers;
    std::unique_ptr<core::LooseAssetSource> m_source;
    std::unique_ptr<core::AssetLoader> m_loader; // Of m_source.
    core::TypeRegistry m_types;
    ComponentRegistry m_components;
    std::optional<PrefabLibrary> m_prefabs; // Replaced in place by Reload, so that its address stays.
    SceneExtractor m_extractor;
};

} // namespace reality::engine
