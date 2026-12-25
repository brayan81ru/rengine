#include <RealityEditor/Gizmos/GizmoDrawing.h>

#include <RealityEditor/Gizmos/GizmoDrag.h>
#include <RealityEditor/Gizmos/GizmoGeometry.h>
#include <RealityEditor/Viewport/ViewportProjection.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace reality::editor
{
namespace
{

// The sizes of the previous editor (TransformGizmoDraw.cpp), at 100 %.
constexpr float kAxisStroke = 3.4f;
constexpr float kAxisActiveStroke = 5.0f;
constexpr float kRingStroke = 3.0f;
constexpr float kRingActiveStroke = 5.0f;
constexpr float kPlaneStroke = 2.0f;
constexpr float kPlaneActiveStroke = 2.5f;
constexpr float kPreviewStroke = 1.6f;
constexpr float kRotatePreviewStroke = 2.6f;
constexpr float kViewRingStroke = 2.4f;
constexpr float kViewRingActiveStroke = 4.0f;
constexpr float kCenterSize = 18.0f;
constexpr float kMoveCenterRadius = 10.5f;
constexpr float kAxisPixels = 122.0f;
constexpr ImU32 kHighlight = IM_COL32(255, 255, 255, 255);

void DrawRing(ImDrawList& drawList, const std::vector<GizmoGeometry::RingPoint>& ring, ImU32 color, float thickness)
{
    for (std::size_t i = 1; i < ring.size(); ++i)
    {
        if (!ring[i].isStart)
        {
            drawList.AddLine(ring[i - 1].position, ring[i].position, color, thickness);
        }
    }
}

void DrawDashedLine(ImDrawList& drawList, const ImVec2& start, const ImVec2& end, ImU32 color, float dash, float gap,
                    float thickness)
{
    const float dx = end.x - start.x;
    const float dy = end.y - start.y;
    // Also not endless when a point is far out of the image.
    const float length = std::min(std::hypot(dx, dy), 20000.0f);
    if (length <= 1.0e-4f)
    {
        return;
    }
    const float total = std::hypot(dx, dy);
    const ImVec2 direction(dx / total, dy / total);
    const int count = static_cast<int>(std::ceil(length / (dash + gap)));
    for (int i = 0; i < count; ++i)
    {
        const float from = static_cast<float>(i) * (dash + gap);
        const float to = std::min(from + dash, length);
        drawList.AddLine(ImVec2(start.x + direction.x * from, start.y + direction.y * from),
                         ImVec2(start.x + direction.x * to, start.y + direction.y * to), color, thickness);
    }
}

void DrawNumber(ImDrawList& drawList, const ImVec2& origin, float scale, const char* text)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const ImVec2 position(origin.x + 16.0f * scale, origin.y - 18.0f * scale);
    const ImVec2 size = ImGui::CalcTextSize(text);
    ImVec4 background = palette.overlayShadow;
    background.w = 0.86f;
    ImVec4 color = palette.overlayText;
    color.w = 1.0f;
    drawList.AddRectFilled(position, ImVec2(position.x + size.x + 10.0f * scale, position.y + size.y + 5.0f * scale),
                           ImGui::GetColorU32(background), 4.0f * scale);
    drawList.AddText(ImVec2(position.x + 5.0f * scale, position.y + 2.0f * scale), ImGui::GetColorU32(color), text);
}

} // namespace

void GizmoDrawing::Draw(ImDrawList& drawList, const GizmoGeometry& geometry, GizmoHandle highlighted)
{
    using Kind = GizmoHandle::Kind;
    if (!geometry.IsVisible())
    {
        return;
    }
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const std::array<ImVec4, 3> axisColors{palette.axisX, palette.axisY, palette.axisZ};
    const float scale = geometry.GetScale();
    const ImVec2 origin = geometry.GetOrigin();

    if (geometry.GetTool() == GizmoTool::Rotate)
    {
        const auto& rings = geometry.GetRings();
        const bool isView = highlighted.m_kind == Kind::View;
        DrawRing(drawList, rings[3], isView ? kHighlight : ImGui::GetColorU32(palette.textMuted),
                 (isView ? kViewRingActiveStroke : kViewRingStroke) * scale);
        // The highlighted one last, on top.
        for (int pass = 0; pass < 2; ++pass)
        {
            for (std::uint8_t i = 0; i < 3; ++i)
            {
                const bool isActive = highlighted == GizmoHandle{Kind::Axis, i};
                if (isActive == (pass == 1))
                {
                    DrawRing(drawList, rings[i], isActive ? kHighlight : ImGui::GetColorU32(axisColors[i]),
                             (isActive ? kRingActiveStroke : kRingStroke) * scale);
                }
            }
        }
        return;
    }

    for (std::uint8_t i = 0; i < 3; ++i)
    {
        const std::vector<ImVec2>& plane = geometry.GetPlanes()[i];
        if (plane.size() < 4)
        {
            continue;
        }
        const bool isActive = highlighted == GizmoHandle{Kind::Plane, i};
        const ImU32 color = ImGui::GetColorU32(axisColors[i]);
        ImVec4 fill = isActive ? ImVec4(1.0f, 1.0f, 1.0f, 0.46f) : axisColors[i];
        if (!isActive)
        {
            fill.w = 0.30f;
        }
        const ImVec2 center((plane[0].x + plane[1].x + plane[2].x + plane[3].x) * 0.25f,
                            (plane[0].y + plane[1].y + plane[2].y + plane[3].y) * 0.25f);
        drawList.AddLine(origin, center, color, (isActive ? 1.8f : 1.3f) * scale);
        drawList.AddConvexPolyFilled(plane.data(), static_cast<int>(plane.size()), ImGui::GetColorU32(fill));
        drawList.AddPolyline(plane.data(), static_cast<int>(plane.size()), isActive ? kHighlight : color,
                             (isActive ? kPlaneActiveStroke : kPlaneStroke) * scale, ImDrawFlags_Closed);
    }

    constexpr const char* kLabels[] = {"X", "Y", "Z"};
    const bool isTranslate = geometry.GetTool() == GizmoTool::Translate;
    for (std::uint8_t i = 0; i < 3; ++i)
    {
        const GizmoGeometry::Axis& axis = geometry.GetAxes()[i];
        if (!axis.isVisible)
        {
            continue;
        }
        const bool isActive = highlighted == GizmoHandle{Kind::Axis, i};
        const ImU32 color = isActive ? kHighlight : ImGui::GetColorU32(axisColors[i]);
        const float length = std::max(std::hypot(axis.end.x - origin.x, axis.end.y - origin.y), 1.0f);
        const ImVec2 unit((axis.end.x - origin.x) / length, (axis.end.y - origin.y) / length);
        const ImVec2 normal(-unit.y, unit.x);
        // A shaft stops at the base of the arrow head, which is wider than the tip.
        const float head = isTranslate ? std::min(17.0f * scale, length) : 0.0f;
        const ImVec2 base(axis.end.x - unit.x * head, axis.end.y - unit.y * head);
        drawList.AddLine(origin, base, color, (isActive ? kAxisActiveStroke : kAxisStroke) * scale);
        if (isTranslate)
        {
            const float width = 7.0f * scale;
            drawList.AddTriangleFilled(axis.end, ImVec2(base.x + normal.x * width, base.y + normal.y * width),
                                       ImVec2(base.x - normal.x * width, base.y - normal.y * width), color);
        }
        else
        {
            const float half = 6.5f * scale;
            drawList.AddRectFilled(ImVec2(axis.end.x - half, axis.end.y - half),
                                   ImVec2(axis.end.x + half, axis.end.y + half), color, 1.5f);
        }
        const float fontSize = 12.0f * scale;
        const ImVec2 textSize = ImGui::GetFont()->CalcTextSizeA(fontSize, 10000.0f, 0.0f, kLabels[i]);
        drawList.AddText(ImGui::GetFont(), fontSize,
                         ImVec2(axis.end.x + unit.x * 15.0f * scale - textSize.x * 0.5f,
                                axis.end.y + unit.y * 15.0f * scale - textSize.y * 0.5f),
                         color, kLabels[i]);
    }

    const bool isCenter = highlighted.m_kind == (isTranslate ? Kind::View : Kind::Uniform);
    const ImU32 color = isCenter ? kHighlight : ImGui::GetColorU32(palette.accent);
    if (isTranslate)
    {
        drawList.AddCircleFilled(origin, kMoveCenterRadius * scale, color, 24);
        drawList.AddCircle(origin, kMoveCenterRadius * scale, kHighlight, 24, 2.0f * scale);
    }
    else
    {
        const float half = kCenterSize * 0.5f * scale;
        drawList.AddRectFilled(ImVec2(origin.x - half, origin.y - half), ImVec2(origin.x + half, origin.y + half), color,
                               1.5f);
    }
}

void GizmoDrawing::DrawFeedback(ImDrawList& drawList, const ViewportProjection& projection, const GizmoDrag& drag)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const float scale = theme.GetScale();
    const ImU32 color = ImGui::GetColorU32(theme.GetPalette().accent);
    const GizmoFrame& frame = drag.GetFrame();
    const GizmoDelta& delta = drag.GetDelta();
    const std::optional<ImVec2> start = projection.ToScreen(frame.m_origin);
    if (!start)
    {
        return;
    }
    char text[96];
    ImVec2 anchor = *start;
    if (drag.GetTool() == GizmoTool::Translate)
    {
        const glm::dvec3 position = frame.m_origin + delta.m_translation;
        if (const std::optional<ImVec2> end = projection.ToScreen(position))
        {
            anchor = *end;
            if (delta.m_translation != glm::dvec3(0.0))
            {
                DrawDashedLine(drawList, *start, *end, color, 6.0f * scale, 4.0f * scale, kPreviewStroke * scale);
                drawList.AddCircle(*start, 5.5f * scale, color, 20, kPreviewStroke * scale);
                drawList.AddCircleFilled(*end, 3.5f * scale, color, 16);
            }
        }
        std::snprintf(text, sizeof(text), "Move  %.2f, %.2f, %.2f m", delta.m_translation.x, delta.m_translation.y,
                      delta.m_translation.z);
    }
    else if (drag.GetTool() == GizmoTool::Rotate)
    {
        const glm::dvec3 from = drag.GetStartPoint() - frame.m_origin;
        const double fromLength = glm::length(from);
        // false also for a start that is not finite.
        if (fromLength > 1.0e-9 && std::abs(delta.m_angle) > 1.0e-4)
        {
            const double radius =
                projection.GetUnitSize(frame.m_origin) * static_cast<double>(kAxisPixels * scale) * 0.8;
            const glm::dvec3 u = from / fromLength;
            const glm::dvec3 v = glm::cross(delta.m_axis, u);
            const double angle = glm::radians(std::clamp(delta.m_angle, -360.0, 360.0));
            const int segments = std::clamp(
                static_cast<int>(std::ceil(std::abs(angle) / (2.0 * std::numbers::pi / 64.0))), 2, 64);
            std::array<ImVec2, 65> arc;
            bool isValid = true;
            for (int i = 0; i <= segments && isValid; ++i)
            {
                const double theta = angle * i / segments;
                const std::optional<ImVec2> point =
                    projection.ToScreen(frame.m_origin + (u * std::cos(theta) + v * std::sin(theta)) * radius);
                isValid = point.has_value();
                if (isValid)
                {
                    arc[static_cast<std::size_t>(i)] = *point;
                }
            }
            if (isValid)
            {
                const ImU32 fill = (color & ~IM_COL32_A_MASK) | (64u << IM_COL32_A_SHIFT);
                for (std::size_t i = 1; i <= static_cast<std::size_t>(segments); ++i)
                {
                    drawList.AddTriangleFilled(*start, arc[i - 1], arc[i], fill);
                    drawList.AddLine(arc[i - 1], arc[i], color, kRotatePreviewStroke * scale);
                }
                DrawDashedLine(drawList, *start, arc[0], color, 4.0f * scale, 3.0f * scale, 1.4f * scale);
                DrawDashedLine(drawList, *start, arc[static_cast<std::size_t>(segments)], color, 4.0f * scale,
                               3.0f * scale, 1.4f * scale);
            }
        }
        std::snprintf(text, sizeof(text), "Rotate  %.1f\xC2\xB0", delta.m_angle);
    }
    else
    {
        double factor = delta.m_scale.x;
        if (drag.GetHandle().m_kind == GizmoHandle::Kind::Axis)
        {
            factor = delta.m_scale[drag.GetHandle().m_axis];
        }
        else if (drag.GetHandle().m_kind == GizmoHandle::Kind::Plane)
        {
            factor = delta.m_scale[(drag.GetHandle().m_axis + 1) % 3];
        }
        if (std::abs(factor - 1.0) > 0.005)
        {
            const float radius = std::clamp(64.0f * static_cast<float>(factor), 18.0f, 640.0f) * scale;
            constexpr int kSegments = 48;
            constexpr float kStep = 2.0f * std::numbers::pi_v<float> / kSegments;
            for (int i = 0; i < kSegments; i += 2)
            {
                const float a = kStep * static_cast<float>(i);
                const float b = a + kStep;
                drawList.AddLine(ImVec2(start->x + std::cos(a) * radius, start->y + std::sin(a) * radius),
                                 ImVec2(start->x + std::cos(b) * radius, start->y + std::sin(b) * radius), color,
                                 kPreviewStroke * scale);
            }
        }
        std::snprintf(text, sizeof(text), "Scale  %.2fx", factor);
    }
    DrawNumber(drawList, anchor, scale, text);
}

} // namespace reality::editor
