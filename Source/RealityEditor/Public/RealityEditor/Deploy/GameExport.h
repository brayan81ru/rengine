#pragma once

#include <RealityEditor/Deploy/GameExportDesc.h>
#include <RealityEditor/Deploy/GameExportResult.h>
#include <RealityEditor/Import/CookProgress.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>

namespace reality::editor
{

// Exports the game of the open project by running "AssetCooker --export", the command of the CI, and following what it writes
// (its format is in Tools/AssetCooker, ExportCommandLine). It exports what is on disk: whoever starts it first offers to save
// the scene and to apply the settings.
//
// The sources must not change meanwhile, so it does not run at the same time as a job of CookQueue: the application starts
// it with the queue idle, and passes mayStart = false to CookQueue::Update until it ends.
//
// Ownership: the application. Threads: the Game Thread; the process is waited for in a thread of its own.
class GameExport
{
public:
    explicit GameExport(GameExportDesc desc);
    ~GameExport(); // Cancels and waits for the process to end, well under a second.

    GameExport(const GameExport&) = delete;
    GameExport& operator=(const GameExport&) = delete;

    // profile: one that Assets.rcook has on disk. output: empty for Builds/<profile>. Asserts that it is not busy.
    void Start(std::string profile, std::filesystem::path output = {});

    void Cancel(); // Terminates the process. Update then gives a cancelled result, unless it had already ended.

    // Once per frame. The result, once.
    std::optional<GameExportResult> Update();

    bool IsBusy() const noexcept { return m_running != nullptr; }
    CookProgress GetProgress() const; // For CookProgressOverlay: the profile, and the stage and the seconds as detail.

private:
    struct Running; // Its atomic flags, the stage behind a mutex, and the result.

    GameExportDesc m_desc;
    std::shared_ptr<Running> m_running; // Shared with its thread.
    std::thread m_thread;
    std::chrono::steady_clock::time_point m_started{};
};

} // namespace reality::editor
