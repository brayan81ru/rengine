#pragma once

#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Commands/UndoHistory.h>
#include <RealityEditor/Properties/ComponentPropertySource.h>
#include <RealityEditor/Properties/TransformPropertySource.h>
#include <RealityEditor/Selection/Selection.h>

#include <cstdint>
#include <string_view>

namespace reality::editor
{

class IEditedScene;

// What it takes to edit a scene, shared by its panels and tools: selection, properties and undo. Nothing else goes here.
//
// Whoever changes the structure of the scene does it from an event, such as a click, and never while it iterates a view of
// the registry.
//
// Ownership: the application, one for each scene. The scene must outlive it. Threads: the Game Thread.
class SceneEditState
{
public:
    explicit SceneEditState(IEditedScene& scene) noexcept;

    SceneEditState(const SceneEditState&) = delete;
    SceneEditState& operator=(const SceneEditState&) = delete;

    IEditedScene& GetScene() noexcept { return m_scene; }
    Selection& GetSelection() noexcept { return m_selection; }
    const Selection& GetSelection() const noexcept { return m_selection; }
    UndoHistory& GetHistory() noexcept { return m_history; }
    const UndoHistory& GetHistory() const noexcept { return m_history; }
    PropertyEditSession& GetSession() noexcept { return m_session; }

    // The one of a component: TransformPropertySource for the transform.
    IPropertySource& GetSource(std::string_view component) noexcept;

    // For the commands of the menu: they finish first the edit in progress. false if there is nothing to do.
    bool Undo();
    bool Redo();

    // Before anything is drawn. If the scene is another one (GetGeneration), it starts again: no selection, no history.
    void BeginFrame();

    // After everything has been drawn, and before the extraction: the end of the edits, dead entities out of the selection,
    // and SelectionMarks.
    void EndFrame();

private:
    IEditedScene& m_scene;
    Selection m_selection;
    UndoHistory m_history; // It uses the selection.
    PropertyEditSession m_session; // It uses the history.
    ComponentPropertySource m_components;
    TransformPropertySource m_transforms;
    std::uint64_t m_generation = 0;
};

} // namespace reality::editor
