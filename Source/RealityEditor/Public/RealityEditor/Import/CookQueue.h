#pragma once

#include <RealityEditor/Import/CookProgress.h>
#include <RealityEditor/Import/CookQueueDesc.h>
#include <RealityEditor/Import/CookResult.h>

#include <chrono>
#include <deque>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace reality::editor
{

// Imports and cooks, one job after another, with AssetCooker as a process of its own: what goes wrong there does not
// reach the editor, which links nothing of it.
//
// A job works on a copy of the sources (CookWorkspace) and cooks into a new directory. Only if everything succeeds are
// the imported files copied into the project and the new assets offered; otherwise the project and the assets stay as
// they were. An import creates the .rmeta of what it brings.
//
// Ownership: the application. Threads: the Game Thread; each job runs in a thread of its own. Destroying it during a
// job does not wait: the job is abandoned.
class CookQueue
{
public:
    CookQueue(CookQueueDesc desc, std::string profile);
    ~CookQueue();

    CookQueue(const CookQueue&) = delete;
    CookQueue& operator=(const CookQueue&) = delete;

    // files: of the disk, files or folders. folder: of the project, where they go.
    void Import(std::vector<std::filesystem::path> files, std::string folder);

    // Cooks the sources again. Nothing if a job that has not started will do it.
    void Cook();

    // model: a path inside of the sources. Its materials become assets of their own (AssetCooker --import) and its .rmeta
    // names them; then cooks. Like an import, the project only changes if everything succeeds.
    void ExtractMaterials(std::string model);

    // Of the next jobs; empty: the platform of the editor. A change cooks again.
    void SetProfile(const std::string& profile);
    const std::string& GetProfile() const noexcept { return m_profile; }

    // Once per frame: takes the result of a finished job and starts the next one, unless mayStart is false, such as while
    // the sources are being scanned.
    std::optional<CookResult> Update(bool mayStart = true);

    bool IsBusy() const noexcept { return m_running != nullptr || !m_pending.empty(); }
    CookProgress GetProgress() const;
    const CookQueueDesc& GetDesc() const noexcept { return m_desc; }

private:
    struct Job
    {
        std::vector<std::filesystem::path> m_files{}; // Empty: only cooks.
        std::string m_folder{};
        std::string m_model{}; // Not empty: extracts its materials.
    };
    struct Running;

    static CookResult Run(const CookQueueDesc& desc, const std::string& profile, const Job& job);

    CookQueueDesc m_desc;
    std::string m_profile;
    std::deque<Job> m_pending;
    std::shared_ptr<Running> m_running; // Shared with its thread.
    std::thread m_thread;
    std::chrono::steady_clock::time_point m_started{};
    std::string m_title;
    std::size_t m_completed = 0;
};

} // namespace reality::editor
