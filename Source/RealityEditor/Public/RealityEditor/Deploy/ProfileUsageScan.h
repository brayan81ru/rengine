#pragma once

#include <RealityCore/Threading/TaskHandle.h>
#include <RealityEditor/Deploy/ProfileUsage.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace reality::core
{
class ThreadPool;
class TypeRegistry;
}

namespace reality::editor
{

// Reads every .rmeta of the project in a worker, to tell how many assets have settings for a profile before it is renamed or
// removed.
//
// Ownership: DeployPanel. The ThreadPool and the types must outlive it. Threads: the Game Thread.
class ProfileUsageScan
{
public:
    // types: with AssetMetaTypes, frozen.
    ProfileUsageScan(const core::TypeRegistry& types, core::ThreadPool& workers) noexcept;
    ~ProfileUsageScan(); // Waits for the scan in progress.

    ProfileUsageScan(const ProfileUsageScan&) = delete;
    ProfileUsageScan& operator=(const ProfileUsageScan&) = delete;

    // The result of the previous scan, if it was not taken, is dropped. sourceRoot: ProjectLayout::GetAssetDirectory.
    void Start(std::filesystem::path sourceRoot, std::string profile);

    bool IsScanning() const noexcept { return m_result != nullptr; }

    // Once per frame: the result, once.
    std::optional<ProfileUsage> Take();

private:
    const core::TypeRegistry& m_types;
    core::ThreadPool& m_workers;
    std::shared_ptr<ProfileUsage> m_result; // Shared with the task. Null: none.
    core::TaskHandle m_task;
};

} // namespace reality::editor
