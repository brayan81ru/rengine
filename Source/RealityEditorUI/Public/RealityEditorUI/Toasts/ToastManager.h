#pragma once

#include <RealityEditorUI/Theme/MessageSeverity.h>

#include <imgui.h>

#include <cstddef>
#include <memory>
#include <string>

namespace reality::editorui
{

// Notices that go away on their own. For what the user must answer, or cannot miss, use DialogManager; a toast is not a
// log either: whoever reports an error also logs it.
//
// Each one shows how much time it has left, stops counting while the mouse is over it and can be closed. At most 6 are
// kept: a new one discards the oldest.
//
// CVars, read when used:
// - sys.Editor.Toasts.Enabled: defaults to true. Without it they are neither kept nor drawn.
// - sys.Editor.Toasts.Seconds: how long they last. Defaults to 4, limited to [1, 60].
//
// Ownership: the application. Threads: the Game Thread; other threads leave their result to it.
class ToastManager
{
public:
    ToastManager();
    ~ToastManager();

    ToastManager(const ToastManager&) = delete;
    ToastManager& operator=(const ToastManager&) = delete;

    // message may be empty.
    void Show(MessageSeverity severity, std::string title, std::string message = {});

    // Once per frame of Dear ImGui, outside of any window. Stacked downwards from topLeft, in the coordinates of the
    // screen of Dear ImGui, with EditorMetrics::toastWidth. The time is the one of Dear ImGui.
    void Draw(ImVec2 topLeft);

    void Clear();
    std::size_t GetCount() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::editorui
