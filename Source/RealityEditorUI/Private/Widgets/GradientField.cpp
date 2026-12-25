// As GradientField of the previous editor of the author (C) Brayan Rivas.
#include <RealityEditorUI/Widgets/GradientField.h>

#include "EditTracker.h"

#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/ColorField.h>
#include <RealityEditorUI/Widgets/NumericField.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace reality::editorui
{
namespace
{

constexpr float kBarHeight = 24.0f;
constexpr float kMarker = 10.0f;
constexpr float kMinimumWidth = 200.0f;
constexpr float kMinimumGap = 0.0005f;

enum Kind : int
{
    None = 0,
    Color,
    Opacity,
};

// The transfer function of sRGB (IEC 61966-2-1), clamped for the screen.
float ToSrgb(float value) noexcept
{
    const float result = value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
    return result > 0.0f ? std::min(result, 1.0f) : 0.0f; // Also a NaN.
}

ImU32 Pack(const glm::vec4& linear) noexcept
{
    return ImGui::ColorConvertFloat4ToU32(
        {ToSrgb(linear.r), ToSrgb(linear.g), ToSrgb(linear.b), std::clamp(linear.a, 0.0f, 1.0f)});
}

struct Range
{
    float start = 0.0f;
    float end = 1.0f;
};

Range Fit(const core::ColorGradient& gradient) noexcept
{
    const bool hasKeys = !gradient.m_color.GetKeys().empty() || !gradient.m_opacity.GetKeys().empty();
    return hasKeys ? Range{std::min(gradient.GetStartTime(), 0.0f), std::max(gradient.GetEndTime(), 1.0f)} : Range{};
}

void DrawBar(ImDrawList& drawList, const ImVec2& min, const ImVec2& max, const core::ColorGradient& gradient,
             const Range& range)
{
    const EditorPalette& palette = EditorTheme::Get().GetPalette();
    drawList.PushClipRect(min, max, true);
    // Squares show through where it is transparent.
    const float cell = std::max((max.y - min.y) * 0.5f, 4.0f);
    drawList.AddRectFilled(min, max, ImGui::ColorConvertFloat4ToU32(palette.checkerLight));
    for (int row = 0; row < 2; ++row)
    {
        for (float x = min.x + static_cast<float>(row) * cell; x < max.x; x += cell * 2.0f)
        {
            const float y = min.y + static_cast<float>(row) * cell;
            drawList.AddRectFilled({x, y}, {x + cell, y + cell},
                                   ImGui::ColorConvertFloat4ToU32(palette.checkerDark));
        }
    }
    const int slices = std::clamp(static_cast<int>((max.x - min.x) * 0.5f), 8, 256);
    const float step = (max.x - min.x) / static_cast<float>(slices);
    ImU32 left = Pack(gradient.Evaluate(range.start));
    for (int i = 0; i < slices; ++i)
    {
        const float t = range.start + (range.end - range.start) * static_cast<float>(i + 1) / static_cast<float>(slices);
        const ImU32 right = Pack(gradient.Evaluate(t));
        drawList.AddRectFilledMultiColor({min.x + step * static_cast<float>(i), min.y},
                                         {min.x + step * static_cast<float>(i + 1), max.y}, left, right, right, left);
        left = right;
    }
    drawList.PopClipRect();
    drawList.AddRect(min, max, ImGui::ColorConvertFloat4ToU32(palette.border));
}

template <class T>
std::vector<core::CurveKey<T>> CopyKeys(const core::ParameterCurve<T>& curve)
{
    return {curve.GetKeys().begin(), curve.GetKeys().end()};
}

template <class T>
float ClampTime(const std::vector<core::CurveKey<T>>& keys, std::size_t index, float time) noexcept
{
    if (index > 0)
    {
        time = std::max(time, keys[index - 1].m_time + kMinimumGap);
    }
    if (index + 1 < keys.size())
    {
        time = std::min(time, keys[index + 1].m_time - kMinimumGap);
    }
    return std::isfinite(time) ? time : keys[index].m_time;
}

// Adds a key with what the curve gives there, or white without keys. -1: there is one at that time.
template <class T>
int Insert(core::ParameterCurve<T>& curve, float time)
{
    auto keys = CopyKeys(curve);
    const auto place = std::ranges::find_if(keys, [time](const core::CurveKey<T>& key) { return key.m_time > time; });
    const auto index = static_cast<int>(place - keys.begin());
    const bool isTaken = std::ranges::any_of(
        keys, [time](const core::CurveKey<T>& key) { return std::abs(key.m_time - time) < kMinimumGap; });
    core::CurveKey<T> added;
    added.m_time = time;
    added.m_value = keys.empty() ? T(1.0f) : curve.Evaluate(time);
    keys.insert(place, added);
    return !isTaken && curve.SetKeys(std::move(keys)) ? index : -1;
}

// The index of the key whose marker is at x. -1: none.
template <class T>
int MarkerAt(const core::ParameterCurve<T>& curve, const Range& range, float left, float width, float x,
             float reach) noexcept
{
    const auto keys = curve.GetKeys();
    for (int i = static_cast<int>(keys.size()) - 1; i >= 0; --i)
    {
        const float at = left + (keys[static_cast<std::size_t>(i)].m_time - range.start) / (range.end - range.start) * width;
        if (std::abs(x - at) <= reach)
        {
            return i;
        }
    }
    return -1;
}

void DrawMarker(ImDrawList& drawList, float x, float edgeY, float direction, float size, ImU32 fill, bool isChosen)
{
    const EditorPalette& palette = EditorTheme::Get().GetPalette();
    const ImU32 edge = ImGui::ColorConvertFloat4ToU32(isChosen ? palette.accent : palette.textMuted);
    const float near = edgeY + direction * size * 0.5f;
    const float far = edgeY + direction * size * 1.5f;
    const ImVec2 min(x - size * 0.5f, std::min(near, far));
    const ImVec2 max(x + size * 0.5f, std::max(near, far));
    drawList.AddTriangleFilled({x, edgeY + direction}, {x + size * 0.5f, near}, {x - size * 0.5f, near}, edge);
    drawList.AddRectFilled(min, max, fill);
    drawList.AddRect(min, max, edge, 0.0f, ImDrawFlags_None, isChosen ? 2.0f : 1.0f);
}

} // namespace

EditResult GradientField::Draw(const char* id, core::ColorGradient& gradient, float width)
{
    const float scale = EditorTheme::Get().GetScale();
    const float marker = kMarker * scale;
    const float barHeight = kBarHeight * scale;

    ImGui::PushID(id);
    EditTracker tracker(ImGui::GetID("##Gradient"));
    ImGuiStorage* const storage = ImGui::GetStateStorage();
    const ImGuiID kindKey = ImGui::GetID("kind");
    const ImGuiID selectedKey = ImGui::GetID("selected");
    const ImGuiID dragKey = ImGui::GetID("drag");
    const ImGuiID pickerKey = ImGui::GetID("picker");
    const ImGuiID startKey = ImGui::GetID("start");
    const ImGuiID endKey = ImGui::GetID("end");

    int kind = storage->GetInt(kindKey, None);
    int selected = storage->GetInt(selectedKey, 0);
    const auto countOf = [&gradient](int which) {
        return static_cast<int>(which == Color ? gradient.m_color.GetKeys().size()
                                               : gradient.m_opacity.GetKeys().size());
    };
    if (kind != None && selected >= countOf(kind))
    {
        kind = None;
    }
    bool isDragging = ImGui::IsMouseDown(ImGuiMouseButton_Left) && storage->GetBool(dragKey);
    bool isPickerOpen = storage->GetBool(pickerKey);
    bool isChanged = false;

    ImGui::BeginGroup();
    if (width <= 0.0f)
    {
        width = std::max(ImGui::GetContentRegionAvail().x, kMinimumWidth * scale);
    }
    // Inset, so that the markers at the ends are not cut.
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const ImVec2 barMin(corner.x + marker, corner.y + marker * 1.7f);
    const ImVec2 barMax(corner.x + width - marker, barMin.y + barHeight);
    const float barWidth = barMax.x - barMin.x;
    ImGui::InvisibleButton("##Bar", ImVec2(width, barHeight + marker * 3.4f),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool isHovered = ImGui::IsItemHovered();
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    // The range holds still while dragging.
    const Range range = isDragging ? Range{storage->GetFloat(startKey, 0.0f), storage->GetFloat(endKey, 1.0f)}
                                   : Fit(gradient);
    const float mouseTime = range.start + (mouse.x - barMin.x) / barWidth * (range.end - range.start);
    const int side = mouse.y < barMin.y ? Opacity : Color;
    int under = -1;
    if (isHovered && (mouse.y < barMin.y || mouse.y > barMax.y))
    {
        under = side == Color ? MarkerAt(gradient.m_color, range, barMin.x, barWidth, mouse.x, marker * 0.7f)
                              : MarkerAt(gradient.m_opacity, range, barMin.x, barWidth, mouse.x, marker * 0.7f);
    }
    const auto remove = [&](int which, int index) {
        if (which == None || index < 0 || countOf(which) <= 1)
        {
            return;
        }
        if (which == Color)
        {
            gradient.m_color.RemoveKey(static_cast<std::size_t>(index));
        }
        else
        {
            gradient.m_opacity.RemoveKey(static_cast<std::size_t>(index));
        }
        kind = None;
        isDragging = false;
        isChanged = true;
    };
    if (isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        isDragging = under >= 0;
        kind = under >= 0 ? side : None;
        selected = under;
        if (under < 0 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            const int added = side == Color ? Insert(gradient.m_color, mouseTime)
                                            : Insert(gradient.m_opacity, mouseTime);
            if (added >= 0)
            {
                kind = side;
                selected = added;
                isDragging = true;
                isChanged = true;
            }
        }
    }
    const auto move = [&](float time) {
        const auto index = static_cast<std::size_t>(selected);
        const auto apply = [&](auto& curve) {
            auto keys = CopyKeys(curve);
            keys[index].m_time = ClampTime(keys, index, time);
            isChanged = curve.SetKeys(std::move(keys)) || isChanged;
        };
        if (kind == Color)
        {
            apply(gradient.m_color);
        }
        else
        {
            apply(gradient.m_opacity);
        }
    };
    if (isDragging && kind != None && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 2.0f))
    {
        move(ImGui::GetIO().KeyCtrl ? std::round(mouseTime * 20.0f) / 20.0f : mouseTime);
    }
    if (under >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
    {
        remove(side, under);
    }
    if (isHovered && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
    {
        remove(kind, selected);
    }

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    DrawBar(drawList, barMin, barMax, gradient, range);
    const auto position = [&](float time) {
        return barMin.x + (time - range.start) / (range.end - range.start) * barWidth;
    };
    for (std::size_t i = 0; i < gradient.m_color.GetKeys().size(); ++i)
    {
        const auto& key = gradient.m_color.GetKeys()[i];
        DrawMarker(drawList, position(key.m_time), barMax.y, 1.0f, marker, Pack(glm::vec4(key.m_value, 1.0f)),
                   kind == Color && selected == static_cast<int>(i));
    }
    for (std::size_t i = 0; i < gradient.m_opacity.GetKeys().size(); ++i)
    {
        const auto& key = gradient.m_opacity.GetKeys()[i];
        const float gray = std::clamp(key.m_value, 0.0f, 1.0f);
        DrawMarker(drawList, position(key.m_time), barMin.y, -1.0f, marker,
                   ImGui::ColorConvertFloat4ToU32({gray, gray, gray, 1.0f}),
                   kind == Opacity && selected == static_cast<int>(i));
    }

    // The values of the selected key.
    if (kind == None)
    {
        ImGui::TextDisabled("Above: opacity. Below: color. Double click: add.");
        isPickerOpen = false;
    }
    else
    {
        const auto index = static_cast<std::size_t>(selected);
        const auto row = [width, scale](const char* label) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", label);
            ImGui::SameLine(70.0f * scale);
            ImGui::SetNextItemWidth(std::max(width - 70.0f * scale, 1.0f));
        };
        if (kind == Color)
        {
            auto keys = CopyKeys(gradient.m_color);
            row("Color");
            const EditResult result = ColorField("##Color", keys[index].m_value, true);
            isPickerOpen = (isPickerOpen || result.started) && !result.finished && !result.cancelled;
            if (result.changed)
            {
                isChanged = gradient.m_color.SetKeys(std::move(keys)) || isChanged;
            }
        }
        else
        {
            auto keys = CopyKeys(gradient.m_opacity);
            row("Opacity");
            NumericFieldDesc<float> desc;
            desc.minimum = 0.0f;
            desc.maximum = 1.0f;
            desc.step = 0.005f;
            if (NumericField("##Opacity", keys[index].m_value, desc).changed)
            {
                isChanged = gradient.m_opacity.SetKeys(std::move(keys)) || isChanged;
            }
            isPickerOpen = false;
        }
        row("Time");
        float time = kind == Color ? gradient.m_color.GetKeys()[index].m_time
                                   : gradient.m_opacity.GetKeys()[index].m_time;
        if (NumericField("##Time", time).changed)
        {
            move(time);
        }
        ImGui::BeginDisabled(countOf(kind) <= 1);
        if (Button("Delete Key"))
        {
            remove(kind, selected);
        }
        ImGui::EndDisabled();
    }
    ImGui::EndGroup();
    const bool isActive = ImGui::IsItemActive();

    storage->SetInt(kindKey, kind);
    storage->SetInt(selectedKey, selected);
    storage->SetBool(dragKey, isDragging);
    storage->SetBool(pickerKey, isPickerOpen);
    storage->SetFloat(startKey, range.start);
    storage->SetFloat(endKey, range.end);
    ImGui::PopID();
    return tracker.Finish(isDragging || isActive || isPickerOpen, isChanged);
}

void GradientField::DrawPreview(ImDrawList& drawList, const ImVec2& min, const ImVec2& max,
                                const core::ColorGradient& gradient)
{
    DrawBar(drawList, min, max, gradient, Fit(gradient));
}

} // namespace reality::editorui
