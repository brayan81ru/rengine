#include <RealityEditor/Inspector/CurveDrawer.h>

#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Properties/PropertyDescription.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Properties/PropertyReading.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/CurveField.h>

#include <imgui.h>

#include <algorithm>

namespace reality::editor
{
namespace
{

template <class T>
bool DrawCurve(const InspectorContext& context, const PropertyHandle& property, PropertyReading& reading)
{
    core::ParameterCurve<T>* const curve = reading.m_value.Get<core::ParameterCurve<T>>();
    if (curve == nullptr)
    {
        return false;
    }
    const float scale = editorui::EditorTheme::Get().GetScale();
    const ImVec2 size(std::max(ImGui::CalcItemWidth(), 1.0f), ImGui::GetFrameHeight());
    if (ImGui::InvisibleButton("##Value", size))
    {
        ImGui::OpenPopup("##CurveEditor");
    }
    editorui::CurveField::DrawPreview(*ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                      *curve);
    ImGui::SetItemTooltip(reading.IsMixed() ? "Different in the selection. Click to edit." : "Click to edit");
    // The popup has the size of the text of the interface, whatever that of the field, such as one on a zoomed node.
    const editorui::FontScope font(editorui::FontRole::Body);
    if (ImGui::BeginPopup("##CurveEditor"))
    {
        const editorui::EditResult result = editorui::CurveField::Draw("##Curve", *curve, ImVec2(340.0f * scale, 0.0f));
        static_cast<void>(context.session.Apply(property, result, reading.m_value));
        ImGui::EndPopup();
    }
    return true;
}

} // namespace

void CurveDrawer::Draw(const InspectorContext& context, const PropertyHandle& property, const PropertyDescription&,
                       PropertyReading& reading)
{
    static_cast<void>(DrawCurve<float>(context, property, reading) || DrawCurve<glm::vec2>(context, property, reading)
                      || DrawCurve<glm::vec3>(context, property, reading)
                      || DrawCurve<glm::vec4>(context, property, reading));
}

} // namespace reality::editor
