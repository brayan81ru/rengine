#include <RealityEngine/Console/ConsoleView.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityEngine/Console/Console.h>

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace reality::engine
{
namespace
{

core::CVar<bool> CVarEnabled("sys.Console.Enabled", REALITY_SHIPPING == 0, "Whether the console can be opened.",
                             core::CVarFlags::DevelopmentOnly);
core::CVar<float> CVarHeight("sys.Console.Height", 0.5f, "Part of the screen that the console covers, [0.1, 1].");
core::CVar<float> CVarOpacity("sys.Console.Opacity", 0.85f, "Opacity of the background of the console, [0, 1].");

constexpr const char* kWindowName = "##console";

float Clamped(float value, float low, float high) noexcept
{
    return std::isfinite(value) ? std::clamp(value, low, high) : low;
}

// Colors of sRGB, as Dear ImGui expects them.
ImVec4 GetColor(core::LogLevel level)
{
    switch (level)
    {
    case core::LogLevel::Trace:
    case core::LogLevel::Debug: return ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
    case core::LogLevel::Warning: return ImVec4(1.0f, 0.8f, 0.2f, 1.0f);
    case core::LogLevel::Error:
    case core::LogLevel::Fatal: return ImVec4(1.0f, 0.4f, 0.4f, 1.0f);
    default: return ImGui::GetStyleColorVec4(ImGuiCol_Text);
    }
}

int OnInputText(ImGuiInputTextCallbackData* data)
{
    Console& console = *static_cast<Console*>(data->UserData);
    if (data->EventFlag == ImGuiInputTextFlags_CallbackCompletion)
    {
        const std::string_view completed =
            console.Complete(std::string_view(data->Buf, static_cast<std::size_t>(data->CursorPos)));
        data->DeleteChars(0, data->CursorPos);
        data->CursorPos = 0;
        data->InsertChars(0, completed.data(), completed.data() + completed.size());
    }
    else if (data->EventFlag == ImGuiInputTextFlags_CallbackHistory)
    {
        const std::string_view current(data->Buf, static_cast<std::size_t>(data->BufTextLen));
        const std::string line(data->EventKey == ImGuiKey_UpArrow ? console.GetHistory().GetPrevious(current)
                                                                   : console.GetHistory().GetNext(current));
        data->DeleteChars(0, data->BufTextLen);
        data->InsertChars(0, line.data(), line.data() + line.size());
    }
    return 0;
}

// Only the lines in view are laid out; those that may wrap, always, because their height is not known otherwise.
void DrawLines(const ConsoleOutput& output)
{
    const float width = ImGui::GetContentRegionAvail().x;
    const float advance = ImGui::GetFontBaked()->GetCharAdvance('M');
    const float lineHeight = ImGui::GetTextLineHeight();
    const float spacing = ImGui::GetStyle().ItemSpacing.y;
    const float top = ImGui::GetWindowPos().y;
    const float bottom = top + ImGui::GetWindowSize().y;
    const bool isFollowing = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;

    // Lines that are dropped above move the rest up: a view that was scrolled up goes with them. Those that wrapped
    // count as one.
    ImGuiStorage& storage = *ImGui::GetStateStorage();
    const ImGuiID droppedId = ImGui::GetID("dropped");
    const int dropped = static_cast<int>(output.GetAddedCount() - output.GetLines().size());
    const int newlyDropped = dropped - storage.GetInt(droppedId, dropped);
    storage.SetInt(droppedId, dropped);
    if (!isFollowing && newlyDropped > 0)
    {
        ImGui::SetScrollY(std::max(ImGui::GetScrollY() - static_cast<float>(newlyDropped) * (lineHeight + spacing),
                                   0.0f));
    }

    float skipped = 0.0f; // Height of the lines out of view since the last one drawn.
    const auto flush = [&skipped, spacing] {
        if (skipped > 0.0f)
        {
            ImGui::Dummy(ImVec2(0.0f, skipped - spacing));
            skipped = 0.0f;
        }
    };
    ImGui::PushTextWrapPos(0.0f);
    for (const ConsoleLine& line : output.GetLines())
    {
        const bool isShort = static_cast<float>(line.text.size()) * advance <= width
            && line.text.find('\t') == std::string::npos;
        if (isShort)
        {
            const float y = ImGui::GetCursorScreenPos().y + skipped;
            if (y > bottom || y + lineHeight < top)
            {
                skipped += lineHeight + spacing;
                continue;
            }
        }
        flush();
        ImGui::PushStyleColor(ImGuiCol_Text, GetColor(line.level));
        ImGui::TextUnformatted(line.text.data(), line.text.data() + line.text.size());
        ImGui::PopStyleColor();
    }
    flush();
    ImGui::PopTextWrapPos();

    if (isFollowing)
    {
        ImGui::SetScrollHereY(1.0f);
    }
}

// By itself, Dear ImGui would give the focus of a window that closes to another one.
void ReleaseFocus()
{
    const ImGuiWindow* const focused = ImGui::GetCurrentContext()->NavWindow;
    if (focused != nullptr && focused->RootWindow == ImGui::FindWindowByName(kWindowName))
    {
        ImGui::SetWindowFocus(nullptr);
    }
}

} // namespace

void ConsoleView::Draw()
{
    m_console.Update();

    ImGuiIO& io = ImGui::GetIO();
    if (!CVarEnabled.Get())
    {
        SetOpen(false);
    }
    else
    {
        // The physical key above Tab: whatever its character is, it is not written.
        if (ImGui::IsKeyPressed(ImGuiKey_GraveAccent, false))
        {
            SetOpen(!m_isOpen);
        }
        if (ImGui::IsKeyDown(ImGuiKey_GraveAccent))
        {
            io.InputQueueCharacters.resize(0);
        }
        // Before the line, which would give back the text that it had when it got the focus.
        if (m_isOpen && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            SetOpen(false);
        }
    }
    if (!m_isOpen)
    {
        ReleaseFocus();
        return;
    }

    const float height = io.DisplaySize.y * Clamped(CVarHeight.Get(), 0.1f, 1.0f);
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, height));
    ImGui::SetNextWindowBgAlpha(Clamped(CVarOpacity.Get(), 0.0f, 1.0f));
    if (m_isFocusPending)
    {
        ImGui::SetNextWindowFocus();
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    const bool isVisible = ImGui::Begin(kWindowName, nullptr,
                                        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
                                            | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar();
    if (isVisible)
    {
        const float footer = ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeight();
        if (ImGui::BeginChild("lines", ImVec2(0.0f, -footer), ImGuiChildFlags_None))
        {
            DrawLines(m_console.GetOutput());
        }
        ImGui::EndChild();

        if (m_isFocusPending)
        {
            ImGui::SetKeyboardFocusHere();
            m_isFocusPending = false;
        }
        ImGui::SetNextItemWidth(-1.0f);
        const ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue
            | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory;
        if (ImGui::InputText("##line", &m_line, flags, &OnInputText, &m_console))
        {
            m_console.Execute(m_line);
            m_line.clear();
            ImGui::SetKeyboardFocusHere(-1);
        }
    }
    ImGui::End();
}

} // namespace reality::engine
