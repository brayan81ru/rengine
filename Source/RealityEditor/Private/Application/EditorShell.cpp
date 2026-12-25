#include <RealityEditor/Application/EditorShell.h>

#include <RealityEditor/Application/LevelToolbar.h>

#include <RealityEditorUI/Commands/ShortcutContext.h>
#include <RealityEditorUI/Commands/ShortcutText.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/MenuItem.h>

#include <algorithm>
#include <utility>

namespace reality::editor
{
namespace
{

struct CameraHelp
{
    const char* action;
    const char* keys;
};

constexpr CameraHelp kCameraHelp[] = {
    {"Fly", "Right button + W A S D Q E"}, {"Faster", "Left Shift"},
    {"Fly speed", "Right button + wheel"}, {"Orbit", "Alt + left button"},
    {"Pan", "Middle button"},              {"Zoom", "Wheel, or Alt + right button"},
};

void HelpRow(const char* action, const char* keys)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(action);
    ImGui::TableNextColumn();
    editorui::MutedText(keys);
}

} // namespace

EditorShell::EditorShell()
    : m_menuBar(m_commands)
{
    for (const char* menu : {"File", "Edit", "Create", "Window", "Playback", "Help"})
    {
        m_menuBar.AddMenu(menu);
    }
    AddBasicCommands();
}

EditorShell::~EditorShell() = default;

void EditorShell::RequestQuit()
{
    if (!m_quitGuard)
    {
        m_isQuitRequested = true;
    }
    // With a dialog open, such as the one of a previous request, it is asked nothing else.
    else if (m_dialogs.GetPendingCount() == 0)
    {
        m_quitGuard([this] { m_isQuitRequested = true; });
    }
}

void EditorShell::AddBasicCommands()
{
    m_commands.Add({.id = "app.quit",
                    .label = "Quit",
                    .icon = editorui::Icon::Close,
                    .shortcut = ImGuiMod_Ctrl | ImGuiKey_Q,
                    .execute = [this] { RequestQuit(); }});
    m_commands.Add({.id = "window.gallery",
                    .label = "Widget Gallery",
                    .execute = [this] { m_gallery.SetOpen(!m_gallery.IsOpen()); },
                    .isChecked = [this] { return m_gallery.IsOpen(); }});
    m_commands.Add({.id = "window.reset",
                    .label = "Reset Layout",
                    .icon = editorui::Icon::Reset,
                    .execute = [this] { m_panels.ResetLayout(); }});
    m_commands.Add({.id = "help.shortcuts",
                    .label = "Editor Shortcuts",
                    .icon = editorui::Icon::Info,
                    .shortcut = ImGuiKey_F1,
                    .execute = [this] {
                        m_dialogs.ShowCustom("Editor Shortcuts", [this] {
                            if (!ImGui::BeginTable("##Shortcuts", 2, ImGuiTableFlags_RowBg))
                            {
                                return;
                            }
                            for (const editorui::CommandDesc& command : m_commands.GetCommands())
                            {
                                if (command.shortcut != ImGuiKey_None)
                                {
                                    HelpRow(command.label.c_str(),
                                            editorui::GetShortcutText(command.shortcut).c_str());
                                }
                            }
                            for (const CameraHelp& help : kCameraHelp)
                            {
                                HelpRow(help.action, help.keys);
                            }
                            ImGui::EndTable();
                        });
                    }});

    m_menuBar.AddCustom("Window", [this] { DrawPanelEntries(); });
    m_menuBar.AddCommand("Window", "window.gallery");
    m_menuBar.AddSeparator("Window");
    m_menuBar.AddCommand("Window", "window.reset");
    m_menuBar.AddCommand("Help", "window.gallery");
    m_menuBar.AddCommand("Help", "help.shortcuts");
    m_menuBar.AddCommand("Help", "help.about"); // Of the application, which has the artwork.
}

void EditorShell::DrawPanelEntries()
{
    constexpr std::pair<editorui::PanelRegion, const char*> kRegions[] = {
        {editorui::PanelRegion::Left, "Left"},
        {editorui::PanelRegion::RightTop, "Right Top"},
        {editorui::PanelRegion::RightBottom, "Right Bottom"},
        {editorui::PanelRegion::Bottom, "Bottom"},
    };
    const auto panels = m_panels.GetPanels();
    for (const auto& [region, name] : kRegions)
    {
        if (std::ranges::none_of(panels, [region](const auto& panel) { return panel.region == region; })
            || !ImGui::BeginMenu(name))
        {
            continue;
        }
        for (const editorui::PanelDesc& panel : panels)
        {
            bool isVisible = m_panels.IsVisible(panel.id);
            if (panel.region == region && editorui::ToggleMenuItem(panel.title.c_str(), isVisible))
            {
                if (isVisible)
                {
                    m_panels.Focus(panel.id);
                }
                else
                {
                    m_panels.SetVisible(panel.id, false);
                }
            }
        }
        ImGui::EndMenu();
    }
}

void EditorShell::BeginFrame()
{
    // Here and not in the constructor, so that it stays at the end of File, after the commands of the application.
    if (!m_hasQuitEntry)
    {
        m_hasQuitEntry = true;
        m_menuBar.AddSeparator("File");
        m_menuBar.AddCommand("File", "app.quit");
    }
    const float menuHeight = m_menuBar.Draw();
    m_statusBar.Draw();
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    const float top = menuHeight
        + LevelToolbar::Draw(m_commands, ImVec2(viewport.Pos.x, viewport.Pos.y + menuHeight), viewport.Size.x);
    const float height = viewport.Size.y - top - editorui::StatusBar::GetHeight();
    m_panels.Draw(ImVec2(viewport.Pos.x, viewport.Pos.y + top),
                  ImVec2(viewport.Size.x, std::max(height, 1.0f)));
}

void EditorShell::EndFrame(const FrameEnd& frame)
{
    m_gallery.Draw(m_dialogs, m_toasts);
    m_toasts.Draw(frame.toastOrigin);
    m_dialogs.Draw();
    std::string_view focused = frame.isViewportFocused ? kViewportPanel : m_panels.GetFocusedPanel();
    if (frame.isDocumentActive && (focused.empty() || focused == "inspector"))
    {
        focused = kDocumentPanel;
    }
    m_commands.ProcessShortcuts(
        {.focusedPanel = focused,
         .isTyping = ImGui::GetIO().WantTextInput,
         .isDialogOpen = m_dialogs.GetPendingCount() > 0
             || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel),
         .isNavigating = frame.isNavigating});
}

} // namespace reality::editor
