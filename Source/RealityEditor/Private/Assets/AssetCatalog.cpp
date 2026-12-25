#include <RealityEditor/Assets/AssetCatalog.h>

#include "../EditorLogCategories.h"

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Assets/AssetCatalogScanner.h>

#include <utility>

namespace reality::editor
{

AssetCatalog::AssetCatalog(AssetCatalogDesc desc, core::ThreadPool& workers)
    : m_desc(std::move(desc))
    , m_workers(workers)
{
    assetmeta::AssetMetaTypes::Register(m_types);
    m_types.Freeze();
    Refresh();
}

AssetCatalog::~AssetCatalog()
{
    if (m_result)
    {
        m_workers.Wait(m_task);
    }
}

void AssetCatalog::Refresh()
{
    if (m_result)
    {
        m_isRefreshWanted = true;
        return;
    }
    m_result = std::make_shared<AssetCatalogData>();
    m_task = m_workers.Submit(
        [result = m_result, desc = std::make_shared<const AssetCatalogDesc>(m_desc), types = &m_types] { *result = AssetCatalogScanner::Scan(*desc, *types); },
        core::TaskPriority::Background);
}

void AssetCatalog::SetCooked(std::filesystem::path directory, std::filesystem::path indexFile)
{
    m_desc.m_cookedDirectory = std::move(directory);
    m_desc.m_indexFile = std::move(indexFile);
    Refresh();
}

void AssetCatalog::Update()
{
    if (!m_result || !m_workers.IsComplete(m_task))
    {
        return;
    }
    m_data = std::move(*m_result);
    m_result.reset();
    ++m_generation;
    for (const std::string& warning : m_data.m_warnings)
    {
        REALITY_LOG(LogEditor, Warning, "Assets: {}", warning);
    }
    if (std::exchange(m_isRefreshWanted, false))
    {
        Refresh();
    }
}

void AssetCatalog::Wait()
{
    while (m_result)
    {
        m_workers.Wait(m_task);
        Update();
    }
}

} // namespace reality::editor
