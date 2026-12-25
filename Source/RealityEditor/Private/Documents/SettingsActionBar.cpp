#include <RealityEditor/Documents/SettingsActionBar.h>

#include <RealityEditor/Commands/UndoHistory.h>
#include <RealityEditor/Documents/ISettingsEditor.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEditorUI/Widgets/Button.h>

#include <imgui.h>

namespace reality::editor
{

void SettingsActionBar::Draw(ISettingsEditor& editor, const UndoHistory& history, bool canApply)
{
    const bool isModified = editor.HasUnappliedChanges();
    ImGui::PushID("##SettingsActions");
    if (isModified)
    {
        editorui::Badge("Unsaved", editorui::EditorTheme::Get().GetPalette().warning);
        ImGui::SameLine();
    }
    ImGui::BeginDisabled(!isModified || !canApply);
    const bool isApplied = editorui::Button("Apply", isModified && canApply ? editorui::ButtonStyle::Primary
                                                                            : editorui::ButtonStyle::Normal);
    ImGui::EndDisabled();
    ImGui::SameLine();
    const bool isReverted = editorui::Button("Revert");
    ImGui::SameLine();
    ImGui::BeginDisabled(!history.CanUndo());
    const bool isUndone = editorui::Button("Undo");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!history.CanRedo());
    const bool isRedone = editorui::Button("Redo");
    ImGui::EndDisabled();
    ImGui::PopID();

    // Last: each one may replace the document, and its history with it.
    if (isApplied)
    {
        static_cast<void>(editor.ApplyChanges());
    }
    else if (isReverted)
    {
        editor.DiscardChanges();
    }
    else if (isUndone)
    {
        editor.Undo();
    }
    else if (isRedone)
    {
        editor.Redo();
    }
}

} // namespace reality::editor
