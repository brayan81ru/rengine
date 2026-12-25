#pragma once

namespace reality::editorui
{
class CommandRegistry;
class DialogManager;
class ToastManager;
}

namespace reality::editor
{

class EditorCamera;
class SceneEditState;

// The commands that edit the scene, with the dialogs and the notices of the previous editor:
//   "edit.undo", "edit.redo"      Ctrl+Z, Ctrl+Y      "edit.rename"      F2, with a dialog
//   "edit.duplicate"              Ctrl+D              "edit.delete"      Delete, asks first
//   "edit.selectAll"              Ctrl+A              "edit.deselect"    Escape
//   "view.focus"                  F                   "create.*"         EntityTemplates, under no parent
//
// Those of a letter without Ctrl, Escape and Delete only act in the viewport or in the hierarchy (CommandDesc::panel): a
// second command with the id and ".viewport" at the end shares the function.
//
// Threads: the Game Thread, once, before EditorMenus::Add. Everything given must outlive the registry.
class SceneEditCommands
{
public:
    SceneEditCommands() = delete;

    static void Add(editorui::CommandRegistry& commands, SceneEditState& state, EditorCamera& camera,
                    editorui::DialogManager& dialogs, editorui::ToastManager& toasts);
};

} // namespace reality::editor
