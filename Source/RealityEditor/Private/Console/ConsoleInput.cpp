#include "ConsoleInput.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEngine/Console/Console.h>

#include <imgui_internal.h>
#include <imgui_stdlib.h>

#include <algorithm>

namespace reality::editor
{
namespace
{

constexpr float kListWidth = 720.0f; // Times the scale.
constexpr int kListRows = 8;

} // namespace

int ConsoleInput::OnEvent(ImGuiInputTextCallbackData* data)
{
    ConsoleInput& input = *static_cast<ConsoleInput*>(data->UserData);
    switch (data->EventFlag)
    {
    case ImGuiInputTextFlags_CallbackCompletion:
    {
        const std::string_view completed =
            input.m_console.Complete(std::string_view(data->Buf, static_cast<std::size_t>(data->CursorPos)));
        data->DeleteChars(0, data->CursorPos);
        data->CursorPos = 0;
        data->InsertChars(0, completed.data(), completed.data() + completed.size());
        input.m_isReplaced = true;
        break;
    }
    case ImGuiInputTextFlags_CallbackHistory:
    {
        const std::string_view current(data->Buf, static_cast<std::size_t>(data->BufTextLen));
        engine::ConsoleHistory& history = input.m_console.GetHistory();
        const std::string line(data->EventKey == ImGuiKey_UpArrow ? history.GetPrevious(current)
                                                                   : history.GetNext(current));
        data->DeleteChars(0, data->BufTextLen);
        data->InsertChars(0, line.data(), line.data() + line.size());
        input.m_isReplaced = true;
        break;
    }
    case ImGuiInputTextFlags_CallbackAlways:
        // Focusing selects everything: typing must go on after the line.
        if (input.m_isCursorToEnd)
        {
            data->CursorPos = data->SelectionStart = data->SelectionEnd = data->BufTextLen;
            input.m_isCursorToEnd = false;
        }
        break;
    default: break;
    }
    return 0;
}

void ConsoleInput::RefreshSuggestions()
{
    // Only names: nothing is suggested for the value.
    if (m_line.empty() || m_line.find_first_of(" \t") != std::string::npos)
    {
        m_suggestions.clear();
    }
    else
    {
        m_suggestions = m_console.GetCommands().FindNames(m_line);
    }
}

void ConsoleInput::Draw()
{
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled(">");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0f);
    if (m_focusFrames > 0)
    {
        --m_focusFrames;
        ImGui::SetKeyboardFocusHere();
        m_isCursorToEnd = true;
    }
    const ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCompletion
        | ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackAlways
        | ImGuiInputTextFlags_EscapeClearsAll;
    const bool isEntered =
        ImGui::InputTextWithHint("##Command", "Enter a command or CVar (Tab completes, help explains)", &m_line, flags,
                                 &OnEvent, this);
    const bool isActive = ImGui::IsItemActive();
    const ImVec2 min = ImGui::GetItemRectMin();
    const float width = ImGui::GetItemRectSize().x;
    if (ImGui::IsItemEdited() && !m_isReplaced)
    {
        RefreshSuggestions();
    }
    m_isReplaced = false;

    if (isEntered)
    {
        m_console.Execute(m_line);
        m_line.clear();
        m_suggestions.clear();
        Focus();
    }
    if (!m_suggestions.empty() && !m_line.empty() && (isActive || m_isListHovered))
    {
        DrawSuggestions(min, width);
    }
    else
    {
        m_isListHovered = false;
    }
}

void ConsoleInput::DrawSuggestions(ImVec2 bottomLeft, float width)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const float rowHeight = ImGui::GetTextLineHeight() + ImGui::GetStyle().CellPadding.y * 2.0f;
    const float rows = static_cast<float>(std::min(static_cast<int>(m_suggestions.size()), kListRows));
    ImGui::SetNextWindowPos(bottomLeft, ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(std::min(kListWidth * theme.GetScale(), width), 0.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, theme.GetPalette().popupBg);
    if (ImGui::Begin("##ConsoleSuggestions", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking
                         | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing
                         | ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        m_isListHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows
                                                 | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        if (ImGui::BeginTable("##Rows", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp,
                              ImVec2(0.0f, rows * rowHeight)))
        {
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_None, 0.40f);
            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_None, 0.14f);
            ImGui::TableSetupColumn("Description", ImGuiTableColumnFlags_None, 0.46f);
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(m_suggestions.size()));
            while (clipper.Step())
            {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
                {
                    const std::string& name = m_suggestions[static_cast<std::size_t>(i)];
                    const core::ICVar* const cvar = m_cvars.Find(name); // nullptr: a command.
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    if (ImGui::Selectable(name.c_str(), false, ImGuiSelectableFlags_SpanAllColumns))
                    {
                        m_line = name + ' ';
                        m_suggestions.clear();
                        Focus();
                        ImGui::EndTable();
                        ImGui::End();
                        ImGui::PopStyleColor();
                        return;
                    }
                    ImGui::TableNextColumn();
                    if (cvar != nullptr)
                    {
                        ImGui::TextDisabled("%s", core::CVarText::Format(cvar->GetValue()).c_str());
                    }
                    ImGui::TableNextColumn();
                    if (cvar != nullptr)
                    {
                        const std::string_view help = cvar->GetHelp();
                        ImGui::TextDisabled("%.*s", static_cast<int>(help.size()), help.data());
                    }
                    else
                    {
                        ImGui::TextDisabled("command");
                    }
                }
            }
            ImGui::EndTable();
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
}

} // namespace reality::editor
