#include <RealityEditor/Inspector/GradientDrawer.h>

#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Properties/PropertyDescription.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Properties/PropertyReading.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/GradientField.h>

#include <imgui.h>

#include <algorithm>

namespace reality::editor
{

void GradientDrawer::Draw(const InspectorContext& context, const PropertyHandle& property, const PropertyDescription&,
                          PropertyReading& reading)
{
    core::ColorGradient* const gradient = reading.m_value.Get<core::ColorGradient>();
    if (gradient == nullptr)
    {
        return;
    }
    const float scale = editorui::EditorTheme::Get().GetScale();
    const ImVec2 size(std::max(ImGui::CalcItemWidth(), 1.0f), ImGui::GetFrameHeight());
    if (ImGui::InvisibleButton("##Value", size))
    {
        ImGui::OpenPopup("##GradientEditor");
    }
    editorui::GradientField::DrawPreview(*ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(),
                                         ImGui::GetItemRectMax(), *gradient);
    ImGui::SetItemTooltip(reading.IsMixed() ? "Different in the selection. Click to edit." : "Click to edit");
    const editorui::FontScope font(editorui::FontRole::Body);
    if (ImGui::BeginPopup("##GradientEditor"))
    {
        const editorui::EditResult result = editorui::GradientField::Draw("##Gradient", *gradient, 320.0f * scale);
        static_cast<void>(context.session.Apply(property, result, reading.m_value));
        ImGui::EndPopup();
    }
}

} // namespace reality::editor
