#include <RealityEngine/Game/SceneAssets.h>

#include "Scene/SceneLog.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEngine/Reflection/EngineTypes.h>

#include <utility>
#include <vector>

namespace reality::engine
{
namespace
{

std::unique_ptr<core::LooseAssetSource> OpenSource(const std::filesystem::path& directory)
{
    core::AssetLoadError error = core::AssetLoadError::None;
    auto source = core::LooseAssetSource::Open(directory, error);
    if (!source)
    {
        REALITY_LOG(LogScene, Warning, "There are no cooked assets in {}",
                    core::Paths::ToUtf8(directory).value_or("?"));
    }
    return source;
}

} // namespace

std::unique_ptr<SceneAssets> SceneAssets::Create(const std::filesystem::path& cookedDirectory,
                                                 core::ThreadPool& workers)
{
    auto source = OpenSource(cookedDirectory);
    if (!source)
    {
        return nullptr;
    }
    return std::unique_ptr<SceneAssets>(new SceneAssets(std::move(source), workers));
}

SceneAssets::SceneAssets(std::unique_ptr<core::LooseAssetSource> source, core::ThreadPool& workers)
    : m_workers(workers)
    , m_source(std::move(source))
    , m_loader(std::make_unique<core::AssetLoader>(*m_source, workers))
    , m_extractor(*m_loader)
{
    EngineTypes::Register(m_types);
    EngineTypes::RegisterComponents(m_components, m_types);
    m_types.Freeze();
    m_prefabs.emplace(*m_loader, m_types);
}

SceneAssets::~SceneAssets() = default;

bool SceneAssets::Reload(const std::filesystem::path& cookedDirectory)
{
    auto source = OpenSource(cookedDirectory);
    if (!source)
    {
        return false;
    }
    // Only what the cooker has written differently is read again.
    std::vector<core::AssetId> changed;
    for (const core::ManifestEntry& entry : source->GetManifest().GetEntries())
    {
        const core::ManifestEntry* const previous = m_source->GetManifest().Find(entry.m_id);
        if (previous == nullptr || previous->m_contentHash != entry.m_contentHash)
        {
            changed.push_back(entry.m_id);
        }
    }
    auto loader = std::make_unique<core::AssetLoader>(*source, m_workers);
    m_prefabs.emplace(*loader, m_types);
    m_extractor.Reload(*loader, changed);
    m_loader = std::move(loader); // Before its source.
    m_source = std::move(source);
    return true;
}

} // namespace reality::engine
