#pragma once

#include <string_view>

namespace reality::editor
{

// An editor of settings that nothing sees until they are applied: those of the assets, of the project and of the deployment.
// It has its own undo. Through this, the application asks about what was not applied before it closes or changes of project,
// and sends Ctrl+Z and Ctrl+Y to the panel that has the focus.
//
// Ownership: the application. Threads: the Game Thread.
class ISettingsEditor
{
public:
    virtual ~ISettingsEditor() = default;

    ISettingsEditor(const ISettingsEditor&) = delete;
    ISettingsEditor& operator=(const ISettingsEditor&) = delete;

    virtual std::string_view GetSettingsName() const noexcept = 0; // For the question: "project settings".

    virtual bool HasUnappliedChanges() const = 0;

    // As the button Apply, which also tells the user how it went. false if something could not be written: it stays unapplied.
    virtual bool ApplyChanges() = 0;
    virtual void DiscardChanges() = 0; // As the button Revert: what the disk has now.

    virtual void Undo() = 0;
    virtual void Redo() = 0;

    virtual void EndFrame() = 0; // Once per frame, after everything has been drawn: PropertyEditSession::EndFrame.

protected:
    ISettingsEditor() = default;
};

} // namespace reality::editor
