#pragma once

namespace reality::editor
{

class ISettingsEditor;
class UndoHistory;

// The row Apply, Revert, Undo and Redo of an ISettingsEditor, with the badge "Unsaved" of the previous editor while there
// are changes. The same in every panel of settings.
//
// Stateless. Threads: the Game Thread, during a frame of Dear ImGui.
class SettingsActionBar
{
public:
    SettingsActionBar() = delete;

    // Does what the user presses. history: of the document of editor, for what can be undone. The document may be another one
    // afterwards.
    // canApply: false in a project that is open as read only.
    static void Draw(ISettingsEditor& editor, const UndoHistory& history, bool canApply);
};

} // namespace reality::editor
