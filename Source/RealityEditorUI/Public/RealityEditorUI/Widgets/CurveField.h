#pragma once

#include <RealityCore/CurveParams/ParameterCurve.h>
#include <RealityEditorUI/Widgets/EditResult.h>

#include <imgui.h>

namespace reality::editorui
{

// A curve that can be edited: a plot of all its components, with the values of the selected key under it. A double click
// adds a key, dragging moves it or its tangents, and the right button changes its interpolation or removes it. The plot is
// drawn with ParameterCurve::Evaluate, so it is what the engine uses. As CurveField of the previous editor of the author (C)
// Brayan Rivas.
//
// The curve is always valid: a key does not go past its neighbours. EditResult::changedComponents is 1 for any change: a
// curve is written whole.
//
// Stateless: the selected key is kept by Dear ImGui, by id. Threads: the Game Thread, during a frame of Dear ImGui.
class CurveField
{
public:
    CurveField() = delete;

    // size: of the plot. A width of 0 takes the space there is; a height of 0, that of the theme.
    template <core::CurveParamValue T>
    static EditResult Draw(const char* id, core::ParameterCurve<T>& curve, const ImVec2& size = {});

    // Only the plot, for a row of the inspector or a node.
    template <core::CurveParamValue T>
    static void DrawPreview(ImDrawList& drawList, const ImVec2& min, const ImVec2& max, const core::ParameterCurve<T>& curve);
};

extern template EditResult CurveField::Draw(const char*, core::ParameterCurve<float>&, const ImVec2&);
extern template EditResult CurveField::Draw(const char*, core::ParameterCurve<glm::vec2>&, const ImVec2&);
extern template EditResult CurveField::Draw(const char*, core::ParameterCurve<glm::vec3>&, const ImVec2&);
extern template EditResult CurveField::Draw(const char*, core::ParameterCurve<glm::vec4>&, const ImVec2&);
extern template void CurveField::DrawPreview(ImDrawList&, const ImVec2&, const ImVec2&, const core::ParameterCurve<float>&);
extern template void CurveField::DrawPreview(ImDrawList&, const ImVec2&, const ImVec2&,
                                             const core::ParameterCurve<glm::vec2>&);
extern template void CurveField::DrawPreview(ImDrawList&, const ImVec2&, const ImVec2&,
                                             const core::ParameterCurve<glm::vec3>&);
extern template void CurveField::DrawPreview(ImDrawList&, const ImVec2&, const ImVec2&,
                                             const core::ParameterCurve<glm::vec4>&);

} // namespace reality::editorui
