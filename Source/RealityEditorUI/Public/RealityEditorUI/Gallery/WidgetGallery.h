#pragma once

#include <memory>

namespace reality::editorui
{

class DialogManager;
class ToastManager;

// A window with every widget of this module in every state (normal, disabled, mixed, narrow), all the icons and the colors
// of the skin, to check the look after a change. A new widget is added here in its own ticket.
//
// Ownership: the application. It keeps the values that its widgets edit.
// Threads: the Game Thread. Draw, once per frame of Dear ImGui, outside of any window.
class WidgetGallery
{
public:
    WidgetGallery();
    ~WidgetGallery();

    WidgetGallery(const WidgetGallery&) = delete;
    WidgetGallery& operator=(const WidgetGallery&) = delete;

    void SetOpen(bool isOpen) noexcept { m_isOpen = isOpen; }
    bool IsOpen() const noexcept { return m_isOpen; } // The user may close it.

    // Nothing while it is closed. Its buttons show samples in dialogs and toasts, which the caller draws.
    void Draw(DialogManager& dialogs, ToastManager& toasts);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    bool m_isOpen = false;
};

} // namespace reality::editorui
