#pragma once

#include <RealityCore/Threading/TaskHandle.h>

#include <cstdint>
#include <filesystem>
#include <optional>

namespace reality::core
{
class ThreadPool;
}

namespace reality::editor
{

class SceneDocument;

// A copy of the changes that are not saved, in the folder of the user, for the day when the editor does not close well.
//
// Two files: "Recovery.rscene", and "Recovery.txt" with the path of the original in UTF-8, or empty. The second one is
// written last and deleted first: without it, there is no copy.
//
// CVar sys.Editor.Recovery.Interval: seconds between copies, only if the scene has changed since the last one. Defaults to
// 60; 0: none.
//
// Ownership: the application, after the document. Everything given must outlive it; the destructor waits for the copy in
// progress and does not delete it. Threads: the Game Thread; a worker writes the files.
class SceneRecovery
{
public:
    struct Copy
    {
        std::filesystem::path file{}; // The copy.
        std::filesystem::path original{}; // Empty if the scene had no file.
    };

    // directory: exists. Empty: it does nothing.
    SceneRecovery(SceneDocument& document, core::ThreadPool& workers, std::filesystem::path directory);
    ~SceneRecovery();

    SceneRecovery(const SceneRecovery&) = delete;
    SceneRecovery& operator=(const SceneRecovery&) = delete;

    // At the start, before Update: the copy that another run left, to offer it.
    std::optional<Copy> Find() const;

    // Once per frame. seconds: since the previous one. No copy while a gizmo or a field is being used.
    void Update(double seconds);

    // The copy is no longer needed: the user saved, rejected it, or closes the editor.
    void Discard();

private:
    SceneDocument& m_document;
    core::ThreadPool& m_workers;
    std::filesystem::path m_directory;
    core::TaskHandle m_write;
    double m_elapsed = 0.0;
    std::uint64_t m_copiedState = 0; // UndoHistory::GetStateId.
};

} // namespace reality::editor
