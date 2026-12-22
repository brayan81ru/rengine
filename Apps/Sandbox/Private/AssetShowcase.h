#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <unordered_set>
#include <vector>

namespace reality::core
{
class AssetLoader;
class LooseAssetSource;
class ThreadPool;
} // namespace reality::core

namespace reality::sandbox
{

// The demo of the asset loading: loads every cooked asset in the background, following the dependencies of the
// meshes and materials, and writes its data to the log. Nothing draws them yet, so each file is released once
// it is logged.
//
// Threads: main thread.
class AssetShowcase
{
public:
    // Reads the manifest and asks for the assets that no other one uses. nullptr, logged, if there is none.
    // workers must outlive the object.
    static std::unique_ptr<AssetShowcase> Create(const std::filesystem::path& directory, core::ThreadPool& workers);

    ~AssetShowcase();

    AssetShowcase(const AssetShowcase&) = delete;
    AssetShowcase& operator=(const AssetShowcase&) = delete;

    // Once per frame: logs what has finished and asks for what it uses. Does nothing, and allocates nothing,
    // once everything is loaded.
    void Update();

private:
    AssetShowcase(std::unique_ptr<core::LooseAssetSource> source, core::ThreadPool& workers);

    // Loads an asset of a known type, unless it has been asked for.
    void Request(core::AssetId id);
    // Logs the loads that have finished and removes them. follow: what to do with each loaded one.
    template <class T, class Follow>
    void Poll(std::vector<core::AssetHandle<T>>& pending, const Follow& follow);

    // Declaration order: the loader is destroyed before its source.
    std::unique_ptr<core::LooseAssetSource> m_source;
    std::unique_ptr<core::AssetLoader> m_loader;
    std::unordered_set<std::uint64_t> m_requested;
    std::vector<core::AssetHandle<core::MeshView>> m_meshes;
    std::vector<core::AssetHandle<core::MaterialView>> m_materials;
    std::vector<core::AssetHandle<core::TextureView>> m_textures;
    std::chrono::steady_clock::time_point m_start;
    std::size_t m_loadedCount = 0;
    std::size_t m_failedCount = 0;
    bool m_isDone = false;
};

} // namespace reality::sandbox
