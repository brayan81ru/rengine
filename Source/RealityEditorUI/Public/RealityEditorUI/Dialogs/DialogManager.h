#pragma once

#include <RealityEditorUI/Theme/MessageSeverity.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <string>

namespace reality::editorui
{

// The modal dialogs of the editor, one at a time and in the order in which they were asked for. No panel opens its own.
//
//   dialogs.ShowConfirm({.title = "Delete entities", .message = "...", .confirmLabel = "Delete", .isDestructive = true},
//                       [&] { ... });
//
// The calls only queue it: Draw shows it, and calls the callback of the button after closing it, so that a callback may
// ask for another dialog or destroy whatever it was about. Escape is Cancel. Exactly one of the callbacks of a dialog is
// called, once, unless Clear or the destructor discard it: then none is.
//
// Ownership: the application. What the callbacks capture must outlive this object or a Clear.
// Threads: the Game Thread. Draw, once per frame of Dear ImGui, outside of any window; not from a callback.
class DialogManager
{
public:
    struct ConfirmDesc
    {
        std::string title{};
        std::string message{};
        std::string confirmLabel = "OK";
        bool isDestructive = false; // The button has the style of ButtonStyle::Danger.
        // A third button between Cancel and the confirm one, such as "Don't Save". Empty: there is none.
        std::string alternativeLabel{};
    };

    struct PromptDesc
    {
        std::string title{};
        std::string label{};
        std::string value{}; // The initial one.
        std::string confirmLabel = "OK";
        // The reason why a text is not valid, shown under it, or empty if it is. Called in every frame. Without one,
        // everything except an empty text is valid.
        std::function<std::string(const std::string& value)> validate{};
    };

    DialogManager();
    ~DialogManager();

    DialogManager(const DialogManager&) = delete;
    DialogManager& operator=(const DialogManager&) = delete;

    void ShowMessage(std::string title, std::string message, MessageSeverity severity = MessageSeverity::Info);
    void ShowConfirm(ConfirmDesc desc, std::function<void()> onConfirm, std::function<void()> onCancel = {},
                     std::function<void()> onAlternative = {});

    // onAccept only receives valid text.
    void ShowPrompt(PromptDesc desc, std::function<void(const std::string& value)> onAccept,
                    std::function<void()> onCancel = {});

    // Content of its own, drawn by draw in every frame, with a button that closes it. An empty title leaves out its row.
    void ShowCustom(std::string title, std::function<void()> draw, std::function<void()> onClose = {});

    void Draw();

    // From the draw of a ShowCustom: closes it as its button does.
    void CloseCurrent() noexcept;

    // Closes the current one and forgets the rest.
    void Clear();

    // Including the current one. The shortcuts of the editor do nothing while it is not 0.
    std::size_t GetPendingCount() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::editorui
