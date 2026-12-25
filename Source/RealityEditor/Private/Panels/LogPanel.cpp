#include <RealityEditor/Panels/LogPanel.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEngine/Console/Console.h>

#include <imgui.h>

namespace reality::editor
{

LogPanel::LogPanel(core::CVarRegistry& cvars)
    : m_console(std::make_unique<engine::Console>(cvars))
{
}

LogPanel::~LogPanel() = default;

void LogPanel::Update()
{
    m_console->Update();
}

void LogPanel::Draw()
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const editorui::FontScope font(editorui::FontRole::Small);
    if (ImGui::BeginChild("##Lines", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
    {
        const engine::ConsoleOutput& output = m_console->GetOutput();
        const auto& lines = output.GetLines();
        const bool isAtEnd = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(lines.size()));
        while (clipper.Step())
        {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
            {
                const engine::ConsoleLine& line = lines[static_cast<std::size_t>(i)];
                const ImVec4& color = line.level >= core::LogLevel::Error ? palette.error
                    : line.level == core::LogLevel::Warning               ? palette.warning
                                                                          : palette.text;
                ImGui::PushStyleColor(ImGuiCol_Text, color);
                ImGui::TextUnformatted(line.text.c_str(), line.text.c_str() + line.text.size());
                ImGui::PopStyleColor();
            }
        }
        if (isAtEnd && output.GetAddedCount() != m_seenCount)
        {
            ImGui::SetScrollHereY(1.0f);
            m_seenCount = output.GetAddedCount();
        }
    }
    ImGui::EndChild();
}

} // namespace reality::editor
