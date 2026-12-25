#include <RealityEditorUI/Bars/StatusBar.h>

#include <RealityEditorUI/Bars/BarMetrics.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Theme/ScaleMetrics.h>

#include <imgui.h>

#include <algorithm>
#include <utility>

namespace reality::editorui
{

void StatusBar::AddLeft(std::function<void()> draw)
{
    m_left.push_back(std::move(draw));
}

void StatusBar::AddRight(std::function<void()> draw)
{
    m_right.push_back(std::move(draw));
}

float StatusBar::GetHeight()
{
    return ScaleMetrics(BarMetrics{}, EditorTheme::Get().GetScale()).statusBarHeight;
}

void StatusBar::Draw()
{
    const EditorTheme& theme = EditorTheme::Get();
    const BarMetrics metrics = ScaleMetrics(BarMetrics{}, theme.GetScale());
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport.Pos.x, viewport.Pos.y + viewport.Size.y - metrics.statusBarHeight));
    ImGui::SetNextWindowSize(ImVec2(viewport.Size.x, metrics.statusBarHeight));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                        ImVec2(metrics.statusBarPaddingX, metrics.statusBarPaddingY));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, theme.GetPalette().statusBarBg);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoFocusOnAppearing
        | ImGuiWindowFlags_NoNav;
    if (ImGui::Begin("##StatusBar", nullptr, kFlags))
    {
        const FontScope font(FontRole::Small);
        float leftEnd = 0.0f;
        for (const auto& draw : m_left)
        {
            draw();
            ImGui::SameLine(0.0f, metrics.statusItemGap);
            leftEnd = ImGui::GetCursorPosX();
        }
        const float right = ImGui::GetWindowWidth() - m_rightWidth - metrics.statusBarPaddingX;
        ImGui::SetCursorPos(ImVec2(std::max(right, leftEnd), metrics.statusBarPaddingY));
        ImGui::BeginGroup();
        for (std::size_t i = 0; i < m_right.size(); ++i)
        {
            if (i != 0)
            {
                ImGui::SameLine(0.0f, metrics.statusItemGap);
            }
            m_right[i]();
        }
        ImGui::EndGroup();
        m_rightWidth = ImGui::GetItemRectSize().x;
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

} // namespace reality::editorui
