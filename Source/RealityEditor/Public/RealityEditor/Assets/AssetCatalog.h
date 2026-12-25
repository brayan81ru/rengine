#pragma once

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Threading/TaskHandle.h>
#include <RealityEditor/Assets/AssetCatalogData.h>
#include <RealityEditor/Assets/AssetCatalogDesc.h>

#include <cstdint>
#include <memory>

namespace reality::core
{
class ThreadPool;
}

namespace reality::editor
{

// The assets of the project, scanned by AssetCatalogScanner in a worker, so that the interface never waits for the disk.
// The previous result is kept until the new one is ready.
//
// Ownership: the application. The ThreadPool must outlive it. Threads: the Game Thread.
class AssetCatalog
{
public:
    // Starts the first scan.
    AssetCatalog(AssetCatalogDesc desc, core::ThreadPool& workers);
    ~AssetCatalog(); // Waits for the scan in progress.

    AssetCatalog(const AssetCatalog&) = delete;
    AssetCatalog& operator=(const AssetCatalog&) = delete;

    // Reads the manifest and the index of another cook from now on, such as after cooking again. Scans.
    void SetCooked(std::filesystem::path directory, std::filesystem::path indexFile);

    // Scans again. During a scan, once more after it.
    void Refresh();

    // Once per frame: takes the result of a finished scan. Does not allocate if there is none.
    void Update();

    void Wait(); // Until there is no scan. For tools and tests.

    bool IsScanning() const noexcept { return m_result != nullptr; }
    std::uint64_t GetGeneration() const noexcept { return m_generation; } // Changes with every new result.
    const AssetCatalogData& GetData() const noexcept { return m_data; }
    const AssetCatalogDesc& GetDesc() const noexcept { return m_desc; }
    const AssetCatalogEntry* Find(core::AssetId id) const noexcept { return m_data.Find(id); }

private:
    AssetCatalogDesc m_desc; // The scan reads its own copy.
    core::ThreadPool& m_workers;
    core::TypeRegistry m_types;
    AssetCatalogData m_data;
    std::shared_ptr<AssetCatalogData> m_result; // Of the scan in progress. Null: none.
    core::TaskHandle m_task;
    std::uint64_t m_generation = 0;
    bool m_isRefreshWanted = false;
};

} // namespace reality::editor
