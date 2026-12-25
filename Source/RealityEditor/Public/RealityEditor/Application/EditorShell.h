#pragma once

#include <RealityEditorUI/Bars/MainMenuBar.h>
#include <RealityEditorUI/Bars/StatusBar.h>
#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Gallery/WidgetGallery.h>
#include <RealityEditorUI/Panels/PanelHost.h>
#include <RealityEditorUI/Toasts/ToastManager.h>

#include <imgui.h>

#include <functional>
#include <utility>

namespace reality::editor
{

// The window of the editor without its contents: menu bar, LevelToolbar, status bar, panels, dialogs, toasts, and the
// order in which they are drawn.
// It knows neither scenes nor assets: whoever has them adds its commands, panels and items here.
//
//   shell.BeginFrame();
//   viewport.Draw(shell.GetPanels(), ...);         // In the central area.
//   shell.EndFrame({.toastOrigin = viewport.GetContentPosition(), .isNavigating = viewport.IsNavigating()});
//
// The constructor adds the menus in the order File, Edit, Create, Window, Playback, Help, and what depends on nothing
// else:
//   "app.quit"          File, always the last      "window.gallery"       Window
//   "window.reset"      Window, Reset Layout      "help.shortcuts"       Help, a dialog made from the CommandRegistry
// Help also has "window.gallery", and "help.about" if the application adds it.
// and in Window, one entry for each panel, by region.
//
// Do not add here a pointer to everything: each panel receives in its constructor only what it uses.
//
// Ownership: the application, after the ImGuiSession and the EditorTheme. Threads: the Game Thread, between
// ImGuiSession::BeginFrame and EndFrame.
class EditorShell
{
public:
    struct FrameEnd
    {
        ImVec2 toastOrigin{}; // Top left corner of the scene.
        bool isNavigating = false; // See ShortcutContext.
        bool isViewportFocused = false; // Then the focused panel is kViewportPanel.
        // An asset is in the central area: without a focused panel, such as in its own window, it is kDocumentPanel.
        bool isDocumentActive = false;
    };

    // CommandDesc::panel for the commands of the scene, which is not a panel of PanelHost.
    static constexpr const char* kViewportPanel = "viewport";
    // CommandDesc::panel for the commands of the document of an asset.
    static constexpr const char* kDocumentPanel = "document";

    EditorShell();
    ~EditorShell();

    EditorShell(const EditorShell&) = delete;
    EditorShell& operator=(const EditorShell&) = delete;

    editorui::CommandRegistry& GetCommands() noexcept { return m_commands; }
    editorui::MainMenuBar& GetMenuBar() noexcept { return m_menuBar; }
    editorui::StatusBar& GetStatusBar() noexcept { return m_statusBar; }
    editorui::PanelHost& GetPanels() noexcept { return m_panels; }
    editorui::DialogManager& GetDialogs() noexcept { return m_dialogs; }
    editorui::ToastManager& GetToasts() noexcept { return m_toasts; }
    editorui::WidgetGallery& GetGallery() noexcept { return m_gallery; }

    // The bars and the panels.
    void BeginFrame();

    // The gallery, the toasts and the dialogs; and last the shortcuts, which act on what has been drawn.
    void EndFrame(const FrameEnd& frame);

    // "app.quit", or the button of the window: the application asks for it with RequestQuit. With a guard, such as
    // SceneDocumentCommands::ConfirmChanges, it is only true once the guard calls what it receives.
    void RequestQuit();
    void SetQuitGuard(std::function<void(std::function<void()>)> guard) { m_quitGuard = std::move(guard); }
    bool IsQuitRequested() const noexcept { return m_isQuitRequested; }

private:
    void AddBasicCommands();
    void DrawPanelEntries();

    editorui::CommandRegistry m_commands;
    editorui::MainMenuBar m_menuBar; // It uses the commands.
    editorui::StatusBar m_statusBar;
    editorui::PanelHost m_panels;
    editorui::ToastManager m_toasts;
    editorui::WidgetGallery m_gallery;
    editorui::DialogManager m_dialogs;
    std::function<void(std::function<void()>)> m_quitGuard{};
    bool m_isQuitRequested = false;
    bool m_hasQuitEntry = false; // In File, added by the first BeginFrame.
};

} // namespace reality::editor
