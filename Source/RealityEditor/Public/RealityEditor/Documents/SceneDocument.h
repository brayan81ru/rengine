#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reality::editor
{

class SceneEditState;
class SceneSession;

// The scene as a file: whether it has changes, and saving it. Opening is of SceneSession, which gives a new World, and
// SceneEditState then starts again.
//
// Without dialogs: see SceneDocumentCommands.
//
// Ownership: the application. Everything given must outlive it. Threads: the Game Thread. Saving waits for the disk.
class SceneDocument
{
public:
    SceneDocument(SceneSession& session, SceneEditState& state) noexcept
        : m_session(session)
        , m_state(state)
    {
    }

    SceneDocument(const SceneDocument&) = delete;
    SceneDocument& operator=(const SceneDocument&) = delete;

    SceneSession& GetSession() noexcept { return m_session; }
    SceneEditState& GetState() noexcept { return m_state; }

    // Also with an edit in progress.
    bool IsModified() const noexcept;

    bool HasFile() const noexcept;

    // Not while another scene is being opened.
    bool CanSave() const noexcept;

    // Finishes the edit in progress and writes the whole scene with core::FileSystem::WriteBinary: after a failure, the
    // previous file is as it was. On success, that file is the one of the scene, without changes. file: ends in ".rscene".
    //
    // The reason of the failure, for the user, or empty on success.
    std::string Save(const std::filesystem::path& file);

    // The bytes that Save would write. Empty, with the reason in error, if the scene cannot be saved.
    std::optional<std::vector<std::byte>> Serialize(std::string& error);

private:
    SceneSession& m_session;
    SceneEditState& m_state;
};

} // namespace reality::editor
