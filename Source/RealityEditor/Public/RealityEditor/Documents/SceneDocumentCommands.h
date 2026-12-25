#pragma once

#include <filesystem>
#include <functional>
#include <utility>

namespace reality::editorui
{
class CommandRegistry;
class DialogManager;
class ToastManager;
}

namespace reality::editor
{

class SceneDocument;
class SceneRecovery;

// The commands of the file of the scene, with their dialogs: "scene.new" (Ctrl+N), "scene.open" (Ctrl+O), "scene.save"
// (Ctrl+S), "scene.saveAs" (Ctrl+Shift+S) and "scene.reload". Those that would lose changes ask first: Save, Don't Save or
// Cancel.
//
// Ownership: the application. Everything given must outlive it, and it must outlive the CommandRegistry and the
// DialogManager, which call it. Threads: the Game Thread.
class SceneDocumentCommands
{
public:
    SceneDocumentCommands(SceneDocument& document, SceneRecovery& recovery, editorui::DialogManager& dialogs,
                          editorui::ToastManager& toasts) noexcept;

    SceneDocumentCommands(const SceneDocumentCommands&) = delete;
    SceneDocumentCommands& operator=(const SceneDocumentCommands&) = delete;

    // What "scene.open" shows instead of asking for a path.
    void SetOpenPicker(std::function<void()> picker) { m_openPicker = std::move(picker); }

    // Where "Save Scene As" starts for a scene without file: the assets of the project.
    void SetSaveFolder(std::filesystem::path folder) { m_saveFolder = std::move(folder); }

    // Once, before EditorMenus::Add.
    void Add(editorui::CommandRegistry& commands);

    // Calls action once the scene has no changes or the user gives them up; never if he cancels or the save fails. For
    // whatever closes the scene, such as quitting.
    void ConfirmChanges(std::function<void()> action);

    // Without file, as SaveAs. onSaved: only on success.
    void Save(std::function<void()> onSaved = {});
    void SaveAs(std::function<void()> onSaved = {});

    // At the start: asks whether to open the copy of SceneRecovery::Find, if there is one. startScene: what opens otherwise.
    void OfferRecovery(std::function<void()> startScene);

private:
    void SaveTo(const std::filesystem::path& file, const std::function<void()>& onSaved);

    SceneDocument& m_document;
    SceneRecovery& m_recovery;
    editorui::DialogManager& m_dialogs;
    editorui::ToastManager& m_toasts;
    std::function<void()> m_openPicker{};
    std::filesystem::path m_saveFolder{};
};

} // namespace reality::editor
