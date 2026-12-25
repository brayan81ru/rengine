#include <RealityEditor/Console/ConsolePanel.h>

#include "ConsoleInput.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/ToolbarItems.h>
#include <RealityEngine/Console/Console.h>

#include <imgui.h>

#include <chrono>
#include <cstdio>

// The layout of the console of the previous editor of the author (C) Brayan Rivas.
namespace reality::editor
{
namespace
{

constexpr float kSearchWidth = 220.0f; // Times the scale.

const char* LevelTag(const engine::ConsoleLine& line) noexcept
{
    if (line.text.starts_with("> "))
    {
        return "CMD";
    }
    switch (line.level)
    {
    case core::LogLevel::Trace: return "TRACE";
    case core::LogLevel::Debug: return "DEBUG";
    case core::LogLevel::Warning: return "WARN";
    case core::LogLevel::Error: return "ERROR";
    case core::LogLevel::Fatal: return "FATAL";
    default: return "INFO";
    }
}

ImVec4 LineColor(const engine::ConsoleLine& line) noexcept
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    if (line.level >= core::LogLevel::Error)
    {
        return palette.error;
    }
    if (line.level == core::LogLevel::Warning)
    {
        return palette.warning;
    }
    if (line.text.starts_with("> "))
    {
        return palette.accentHovered;
    }
    return line.level < core::LogLevel::Info ? palette.textMuted : palette.text;
}

} // namespace

ConsolePanel::ConsolePanel(core::CVarRegistry& cvars)
    : m_console(std::make_unique<engine::Console>(cvars))
    , m_input(std::make_unique<ConsoleInput>(*m_console, cvars))
{
}

ConsolePanel::~ConsolePanel() = default;

void ConsolePanel::Update()
{
    m_console->Update();
}

void ConsolePanel::FocusInput() noexcept
{
    m_input->Focus();
}

void ConsolePanel::Draw()
{
    DrawFilters();
    const float footer = ImGui::GetFrameHeightWithSpacing();
    if (ImGui::BeginChild("##Lines", ImVec2(0.0f, -footer), ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_HorizontalScrollbar))
    {
        DrawLines();
    }
    ImGui::EndChild();
    m_input->Draw();
}

bool ConsolePanel::Accepts(const engine::ConsoleLine& line) const noexcept
{
    const bool isLevelShown = line.level >= core::LogLevel::Error ? m_isErrorShown
        : line.level == core::LogLevel::Warning                   ? m_isWarningShown
        : line.level == core::LogLevel::Info                      ? m_isInfoShown
                                                                  : m_isTraceShown;
    return isLevelShown && editorui::MatchesSearch(line.text, m_filter);
}

void ConsolePanel::DrawFilters()
{
    ImGui::SetNextItemWidth(kSearchWidth * editorui::EditorTheme::Get().GetScale());
    editorui::SearchField("##ConsoleFilter", m_filter, "Filter log output...");
    const auto toggle = [](const char* id, editorui::Icon icon, const char* label, const char* tooltip, bool& isShown) {
        ImGui::SameLine();
        if (editorui::IconTextButton(id, icon, label, tooltip, isShown))
        {
            isShown = !isShown;
        }
    };
    toggle("##Info", editorui::Icon::Info, "Info", "Show informational messages", m_isInfoShown);
    toggle("##Warn", editorui::Icon::Warning, "Warn", "Show warnings", m_isWarningShown);
    toggle("##Error", editorui::Icon::Error, "Error", "Show errors", m_isErrorShown);
    toggle("##Trace", editorui::Icon::Code, "Trace", "Show trace and debug messages", m_isTraceShown);
    ImGui::SameLine();
    if (editorui::IconButton("##Clear", editorui::Icon::Trash, "Clear console"))
    {
        m_console->ClearOutput();
    }
    ImGui::SameLine();
    ImGui::Checkbox("Auto-scroll", &m_isAutoScroll);

    m_visible.clear();
    for (const engine::ConsoleLine& line : m_console->GetOutput().GetLines())
    {
        if (Accepts(line))
        {
            m_visible.push_back(&line);
        }
    }
    char count[32];
    std::snprintf(count, sizeof(count), "%zu lines", m_visible.size());
    ImGui::SameLine();
    editorui::ToolbarText(count, true);
}

void ConsolePanel::DrawLines()
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const editorui::FontScope font(editorui::FontRole::Small);
    const std::uint64_t added = m_console->GetOutput().GetAddedCount();
    const bool isAtEnd = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(m_visible.size()));
    while (clipper.Step())
    {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
        {
            const engine::ConsoleLine& line = *m_visible[static_cast<std::size_t>(i)];
            // UTC, as the log files.
            const std::chrono::hh_mm_ss time(std::chrono::floor<std::chrono::milliseconds>(
                line.time - std::chrono::floor<std::chrono::days>(line.time)));
            char stamp[16];
            std::snprintf(stamp, sizeof(stamp), "%02d:%02d:%02d.%03d", static_cast<int>(time.hours().count()),
                          static_cast<int>(time.minutes().count()), static_cast<int>(time.seconds().count()),
                          static_cast<int>(time.subseconds().count()));
            ImGui::PushStyleColor(ImGuiCol_Text, palette.textMuted);
            ImGui::TextUnformatted(stamp);
            ImGui::PopStyleColor();
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Text, LineColor(line));
            ImGui::TextUnformatted(LevelTag(line));
            ImGui::SameLine();
            ImGui::TextUnformatted(line.text.c_str(), line.text.c_str() + line.text.size());
            ImGui::PopStyleColor();
        }
    }
    // Also after scrolling up and back: the end is followed while it is seen.
    if (m_isAutoScroll && isAtEnd && added != m_seenCount)
    {
        ImGui::SetScrollHereY(1.0f);
        m_seenCount = added;
    }
}

} // namespace reality::editor
