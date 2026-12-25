#pragma once

#include <string>

namespace reality::editor
{

class SceneSession;

// The entities of the scene with their type under the node of the scene, read only, as the previous editor showed
// them. The hierarchy of Ticket E.12 gives it names, selection and editing.
//
// Lifetime: the SceneSession, which may be null, must outlive it. Threads: the Game Thread.
class SceneListPanel
{
public:
    explicit SceneListPanel(const SceneSession* session) noexcept
        : m_session(session)
    {
    }

    // The content of its window.
    void Draw();

private:
    const SceneSession* m_session;
    std::string m_search;
    std::string m_root; // The label of the node of the scene.
};

} // namespace reality::editor
