// As CurveField of the previous editor of the author (C) Brayan Rivas.
#include <RealityEditorUI/Widgets/CurveField.h>

#include "EditTracker.h"

#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/ComboField.h>
#include <RealityEditorUI/Widgets/NumericField.h>
#include <RealityEditorUI/Widgets/VectorField.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <vector>

namespace reality::editorui
{
namespace
{

constexpr float kHeight = 150.0f;
constexpr float kMinimumWidth = 200.0f;
constexpr float kPointRadius = 4.5f;
constexpr float kHandleLength = 42.0f;
constexpr float kMinimumGap = 0.0005f; // Between the times of two keys.

enum Drag : int
{
    DragNothing = 0,
    DragPoint,
    DragArrive,
    DragLeave,
};

template <class T>
constexpr int kCount = static_cast<int>(sizeof(T) / sizeof(float));

template <class T>
float Get(const T& value, int component) noexcept
{
    if constexpr (kCount<T> == 1)
    {
        return value;
    }
    else
    {
        return value[component];
    }
}

template <class T>
void Put(T& value, int component, float number) noexcept
{
    if constexpr (kCount<T> == 1)
    {
        value = number;
    }
    else
    {
        value[component] = number;
    }
}

struct Range
{
    float start = 0.0f;
    float end = 1.0f;
    float bottom = 0.0f;
    float top = 1.0f;
};

struct Plot
{
    ImVec2 min{};
    ImVec2 max{};
    Range range{};

    ImVec2 ToScreen(float time, float value) const noexcept
    {
        return {min.x + (time - range.start) / (range.end - range.start) * (max.x - min.x),
                max.y - (value - range.bottom) / (range.top - range.bottom) * (max.y - min.y)};
    }
    float Time(float x) const noexcept
    {
        return range.start + (x - min.x) / std::max(max.x - min.x, 1.0f) * (range.end - range.start);
    }
    float Value(float y) const noexcept
    {
        return range.bottom + (max.y - y) / std::max(max.y - min.y, 1.0f) * (range.top - range.bottom);
    }
};

// Everything that is evaluated, with zero in it and a margin.
template <class T>
Range Fit(const core::ParameterCurve<T>& curve) noexcept
{
    Range range;
    const bool hasKeys = !curve.GetKeys().empty();
    range.start = hasKeys ? std::min(curve.GetStartTime(), 0.0f) : 0.0f;
    range.end = hasKeys ? std::max(curve.GetEndTime(), 1.0f) : 1.0f;
    float low = 0.0f;
    float high = 0.0f;
    constexpr int kSamples = 64;
    for (int i = 0; i <= kSamples; ++i)
    {
        const T value = curve.Evaluate(range.start + (range.end - range.start) * static_cast<float>(i) / kSamples);
        for (int c = 0; c < kCount<T>; ++c)
        {
            low = std::min(low, Get(value, c));
            high = std::max(high, Get(value, c));
        }
    }
    for (const core::CurveKey<T>& key : curve.GetKeys())
    {
        for (int c = 0; c < kCount<T>; ++c)
        {
            low = std::min(low, Get(key.m_value, c));
            high = std::max(high, Get(key.m_value, c));
        }
    }
    if (high - low < 0.0001f)
    {
        high = low + 1.0f;
    }
    const float margin = (high - low) * 0.12f;
    range.bottom = low - margin;
    range.top = high + margin;
    return range;
}

ImVec4 ComponentColor(const EditorPalette& palette, int component, int count) noexcept
{
    if (count == 1)
    {
        return palette.accent;
    }
    return component == 0 ? palette.axisX : component == 1 ? palette.axisY : component == 2 ? palette.axisZ
                                                                                             : palette.text;
}

template <class T>
void DrawLines(ImDrawList& drawList, const Plot& plot, const core::ParameterCurve<T>& curve, float thickness)
{
    const EditorPalette& palette = EditorTheme::Get().GetPalette();
    const int steps = std::clamp(static_cast<int>(plot.max.x - plot.min.x), 8, 1024);
    for (int c = 0; c < kCount<T>; ++c)
    {
        for (int i = 0; i <= steps; ++i)
        {
            const float time = plot.range.start
                + (plot.range.end - plot.range.start) * static_cast<float>(i) / static_cast<float>(steps);
            drawList.PathLineTo(plot.ToScreen(time, Get(curve.Evaluate(time), c)));
        }
        drawList.PathStroke(ImGui::ColorConvertFloat4ToU32(ComponentColor(palette, c, kCount<T>)), ImDrawFlags_None,
                            thickness);
    }
}

// The next of 1, 2 or 5 times a power of ten.
float NiceStep(float rough) noexcept
{
    const float power = std::pow(10.0f, std::floor(std::log10(rough)));
    const float fraction = rough / power;
    return power * (fraction <= 1.0f ? 1.0f : fraction <= 2.0f ? 2.0f : fraction <= 5.0f ? 5.0f : 10.0f);
}

void DrawGrid(ImDrawList& drawList, const Plot& plot)
{
    const EditorPalette& palette = EditorTheme::Get().GetPalette();
    const ImU32 line = ImGui::ColorConvertFloat4ToU32(palette.gridLine);
    for (int quarter = 0; quarter <= 4; ++quarter)
    {
        const float x = plot.min.x + (plot.max.x - plot.min.x) * static_cast<float>(quarter) * 0.25f;
        drawList.AddLine({x, plot.min.y}, {x, plot.max.y}, line);
    }
    const float step = NiceStep((plot.range.top - plot.range.bottom) / 4.0f);
    const float first = std::ceil(plot.range.bottom / step);
    for (int i = 0; i < 16 && (first + static_cast<float>(i)) * step <= plot.range.top; ++i)
    {
        const float value = (first + static_cast<float>(i)) * step;
        const float y = plot.ToScreen(0.0f, value).y;
        const bool isZero = std::abs(value) < step * 0.5f;
        drawList.AddLine({plot.min.x, y}, {plot.max.x, y},
                         isZero ? ImGui::ColorConvertFloat4ToU32(palette.borderStrong) : line);
        char label[24];
        std::snprintf(label, sizeof(label), "%g", static_cast<double>(isZero ? 0.0f : value));
        drawList.AddText({plot.min.x + 4.0f, y - ImGui::GetFontSize()},
                         ImGui::ColorConvertFloat4ToU32(palette.textMuted), label);
    }
}

// The end of a tangent handle: a fixed length on screen along the slope. side: 1 leaves, -1 arrives.
ImVec2 Handle(const Plot& plot, float time, float value, float slope, float side, float length) noexcept
{
    const ImVec2 point = plot.ToScreen(time, value);
    const ImVec2 ahead = plot.ToScreen(time + 1.0f, value + slope);
    const float x = ahead.x - point.x;
    const float y = ahead.y - point.y;
    const float scale = side * length / std::max(std::hypot(x, y), 0.001f);
    return {point.x + x * scale, point.y + y * scale};
}

bool Near(const ImVec2& a, const ImVec2& b, float distance) noexcept
{
    return std::hypot(a.x - b.x, a.y - b.y) <= distance;
}

// A time between those of the neighbours of the key.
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

template <class T>
bool DrawPresets(core::ParameterCurve<T>& curve)
{
    using Key = core::CurveKey<T>;
    using Mode = core::CurveInterpolation;
    const auto key = [](float time, float value, Mode mode) {
        return Key{time, T(value), T(0.0f), T(0.0f), mode};
    };
    bool isChosen = false;
    if (Button("Presets"))
    {
        ImGui::OpenPopup("##Presets");
    }
    if (ImGui::BeginPopup("##Presets"))
    {
        const auto preset = [&](const char* name, std::vector<Key> keys) {
            if (ImGui::MenuItem(name))
            {
                isChosen = curve.SetKeys(std::move(keys));
            }
        };
        preset("Constant", {key(0.0f, 1.0f, Mode::Constant)});
        preset("Ramp Up", {key(0.0f, 0.0f, Mode::Linear), key(1.0f, 1.0f, Mode::Linear)});
        preset("Ramp Down", {key(0.0f, 1.0f, Mode::Linear), key(1.0f, 0.0f, Mode::Linear)});
        preset("Ease In and Out", {key(0.0f, 0.0f, Mode::Cubic), key(1.0f, 1.0f, Mode::Cubic)});
        preset("Bell", {key(0.0f, 0.0f, Mode::Cubic), key(0.5f, 1.0f, Mode::Cubic), key(1.0f, 0.0f, Mode::Cubic)});
        ImGui::EndPopup();
    }
    return isChosen;
}

template <class T>
EditResult ValueOfKey(const char* id, T& value)
{
    if constexpr (kCount<T> == 1)
    {
        return NumericField(id, value);
    }
    else
    {
        return VectorField(id, value);
    }
}

} // namespace

template <core::CurveParamValue T>
EditResult CurveField::Draw(const char* id, core::ParameterCurve<T>& curve, const ImVec2& size)
{
    const EditorTheme& theme = EditorTheme::Get();
    const EditorPalette& palette = theme.GetPalette();
    const float scale = theme.GetScale();
    constexpr int kComponents = kCount<T>;
    const float radius = kPointRadius * scale;

    ImGui::PushID(id);
    EditTracker tracker(ImGui::GetID("##Curve"));
    ImGuiStorage* const storage = ImGui::GetStateStorage();
    const ImGuiID selectedKey = ImGui::GetID("selected");
    const ImGuiID componentKey = ImGui::GetID("component");
    const ImGuiID dragKey = ImGui::GetID("drag");
    const ImGuiID startKey = ImGui::GetID("start");
    const ImGuiID endKey = ImGui::GetID("end");
    const ImGuiID bottomKey = ImGui::GetID("bottom");
    const ImGuiID topKey = ImGui::GetID("top");

    std::vector<core::CurveKey<T>> keys(curve.GetKeys().begin(), curve.GetKeys().end());
    // Stored one higher, so that nothing stored means nothing selected.
    int selected = storage->GetInt(selectedKey, 0) - 1;
    if (selected >= static_cast<int>(keys.size()))
    {
        selected = -1;
    }
    int component = std::clamp(storage->GetInt(componentKey, 0), 0, kComponents - 1);
    int drag = ImGui::IsMouseDown(ImGuiMouseButton_Left) ? storage->GetInt(dragKey, DragNothing) : DragNothing;
    bool isChanged = false;
    const auto apply = [&] {
        if (curve.SetKeys(keys))
        {
            isChanged = true;
        }
    };
    const auto remove = [&](int index) {
        if (index >= 0 && keys.size() > 1)
        {
            keys.erase(keys.begin() + index);
            selected = -1;
            drag = DragNothing;
            apply();
        }
    };

    ImGui::BeginGroup();
    const float width = size.x > 0.0f ? size.x : std::max(ImGui::GetContentRegionAvail().x, kMinimumWidth * scale);
    const float height = size.y > 0.0f ? size.y : kHeight * scale;
    if (DrawPresets(curve))
    {
        keys.assign(curve.GetKeys().begin(), curve.GetKeys().end());
        selected = -1;
        isChanged = true;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%zu keys", keys.size());

    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const ImVec2 end(corner.x + width, corner.y + height);
    ImGui::InvisibleButton("##Plot", ImVec2(width, height),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool isHovered = ImGui::IsItemHovered();
    Plot plot{{corner.x + radius * 2.0f, corner.y + radius * 2.0f}, {end.x - radius * 2.0f, end.y - radius * 2.0f}, {}};
    // The range holds still while dragging, or the point would run away from the mouse.
    if (drag == DragNothing)
    {
        plot.range = Fit(curve);
    }
    else
    {
        plot.range = {storage->GetFloat(startKey, 0.0f), storage->GetFloat(endKey, 1.0f),
                      storage->GetFloat(bottomKey, 0.0f), storage->GetFloat(topKey, 1.0f)};
    }

    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float reach = radius * 2.0f;
    int under = -1;
    int underComponent = 0;
    if (isHovered)
    {
        // Backwards, so that of two points on top of each other the later one is picked.
        for (int i = static_cast<int>(keys.size()) - 1; under < 0 && i >= 0; --i)
        {
            const core::CurveKey<T>& key = keys[static_cast<std::size_t>(i)];
            for (int c = 0; c < kComponents; ++c)
            {
                if (Near(plot.ToScreen(key.m_time, Get(key.m_value, c)), mouse, reach))
                {
                    under = i;
                    underComponent = c;
                    break;
                }
            }
        }
    }
    const auto handle = [&](int index, int c, float side) {
        const core::CurveKey<T>& key = keys[static_cast<std::size_t>(index)];
        return Handle(plot, key.m_time, Get(key.m_value, c),
                      Get(side > 0.0f ? key.m_leaveTangent : key.m_arriveTangent, c), side, kHandleLength * scale);
    };
    // A tangent counts when the segment on its side is cubic.
    const auto hasTangent = [&](int index, float side) {
        const int segment = side > 0.0f ? index : index - 1;
        return segment >= 0 && segment + 1 < static_cast<int>(keys.size())
            && keys[static_cast<std::size_t>(segment)].m_interpolation == core::CurveInterpolation::Cubic;
    };

    if (isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        drag = DragNothing;
        if (selected >= 0)
        {
            if (hasTangent(selected, 1.0f) && Near(handle(selected, component, 1.0f), mouse, reach))
            {
                drag = DragLeave;
            }
            else if (hasTangent(selected, -1.0f) && Near(handle(selected, component, -1.0f), mouse, reach))
            {
                drag = DragArrive;
            }
        }
        if (drag == DragNothing)
        {
            selected = under;
            component = under >= 0 ? underComponent : component;
            drag = under >= 0 ? DragPoint : DragNothing;
        }
        if (under < 0 && drag == DragNothing && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            const float time = plot.Time(mouse.x);
            const bool isFree = std::ranges::none_of(keys, [time](const core::CurveKey<T>& key) {
                return std::abs(key.m_time - time) < kMinimumGap;
            });
            if (isFree)
            {
                core::CurveKey<T> added;
                added.m_time = time;
                added.m_value = curve.Evaluate(time);
                // The component whose line is nearest takes the value under the mouse.
                float nearest = 0.0f;
                for (int c = 0; c < kComponents; ++c)
                {
                    const float distance = std::abs(plot.ToScreen(time, Get(added.m_value, c)).y - mouse.y);
                    if (c == 0 || distance < nearest)
                    {
                        nearest = distance;
                        component = c;
                    }
                }
                Put(added.m_value, component, plot.Value(mouse.y));
                const auto place = std::ranges::find_if(
                    keys, [time](const core::CurveKey<T>& key) { return key.m_time > time; });
                const auto index = place - keys.begin();
                // The segment that is split keeps its interpolation.
                if (index > 0)
                {
                    added.m_interpolation = keys[static_cast<std::size_t>(index - 1)].m_interpolation;
                }
                keys.insert(place, added);
                selected = static_cast<int>(index);
                drag = DragPoint;
                apply();
            }
        }
    }
    if (isHovered && under >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
    {
        selected = under;
        component = underComponent;
        ImGui::OpenPopup("##Key");
    }
    if (drag != DragNothing && selected >= 0 && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 2.0f))
    {
        const auto index = static_cast<std::size_t>(selected);
        core::CurveKey<T>& key = keys[index];
        float time = plot.Time(mouse.x);
        float value = plot.Value(mouse.y);
        if (drag == DragPoint)
        {
            if (ImGui::GetIO().KeyCtrl) // Snaps.
            {
                const float grid = (plot.range.top - plot.range.bottom) / 20.0f;
                time = std::round(time * 20.0f) / 20.0f;
                value = std::round(value / grid) * grid;
            }
            key.m_time = ClampTime(keys, index, time);
            Put(key.m_value, component, value);
        }
        else
        {
            const float run = drag == DragLeave ? std::max(time - key.m_time, 0.005f)
                                                : std::min(time - key.m_time, -0.005f);
            Put(drag == DragLeave ? key.m_leaveTangent : key.m_arriveTangent, component,
                (value - Get(key.m_value, component)) / run);
        }
        apply();
    }
    if (isHovered && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
    {
        remove(selected);
    }

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float rounding = ImGui::GetStyle().FrameRounding;
    drawList.AddRectFilled(corner, end, ImGui::ColorConvertFloat4ToU32(palette.frameBg), rounding);
    drawList.PushClipRect(corner, end, true);
    DrawGrid(drawList, plot);
    DrawLines(drawList, plot, curve, 2.0f * scale);
    if (selected >= 0)
    {
        const core::CurveKey<T>& key = keys[static_cast<std::size_t>(selected)];
        const ImVec2 point = plot.ToScreen(key.m_time, Get(key.m_value, component));
        const ImU32 muted = ImGui::ColorConvertFloat4ToU32(palette.textMuted);
        for (const float side : {1.0f, -1.0f})
        {
            if (hasTangent(selected, side))
            {
                const ImVec2 tip = handle(selected, component, side);
                drawList.AddLine(point, tip, muted, 1.0f);
                drawList.AddCircleFilled(tip, radius * 0.7f, muted);
            }
        }
    }
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        for (int c = 0; c < kComponents; ++c)
        {
            const ImVec2 point = plot.ToScreen(keys[i].m_time, Get(keys[i].m_value, c));
            const bool isChosen = static_cast<int>(i) == selected && c == component;
            drawList.AddCircleFilled(point, radius,
                                     ImGui::ColorConvertFloat4ToU32(
                                         isChosen ? palette.accent : ComponentColor(palette, c, kComponents)));
            if (isChosen)
            {
                drawList.AddCircle(point, radius + 2.0f, ImGui::ColorConvertFloat4ToU32(palette.text), 0, 1.5f);
            }
        }
    }
    drawList.PopClipRect();
    drawList.AddRect(corner, end, ImGui::ColorConvertFloat4ToU32(palette.border), rounding);

    if (ImGui::BeginPopup("##Key"))
    {
        if (selected >= 0)
        {
            core::CurveKey<T>& key = keys[static_cast<std::size_t>(selected)];
            constexpr const char* kModes[] = {"Step", "Linear", "Smooth"};
            for (int mode = 0; mode < 3; ++mode)
            {
                if (ImGui::MenuItem(kModes[mode], nullptr, static_cast<int>(key.m_interpolation) == mode))
                {
                    key.m_interpolation = static_cast<core::CurveInterpolation>(mode);
                    apply();
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete Key", nullptr, false, keys.size() > 1))
            {
                remove(selected);
            }
        }
        ImGui::EndPopup();
    }

    // The values of the selected key.
    if (selected < 0)
    {
        ImGui::TextDisabled("Double click: add a key. Right click: options.");
    }
    else
    {
        const auto index = static_cast<std::size_t>(selected);
        core::CurveKey<T>& key = keys[index];
        const auto row = [width, scale](const char* label) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", label);
            ImGui::SameLine(70.0f * scale);
            ImGui::SetNextItemWidth(std::max(width - 70.0f * scale, 1.0f));
        };
        row("Time");
        float time = key.m_time;
        if (NumericField("##Time", time).changed)
        {
            key.m_time = ClampTime(keys, index, time);
            apply();
        }
        row("Value");
        if (ValueOfKey("##Value", key.m_value).changed)
        {
            apply();
        }
        if (hasTangent(selected, -1.0f))
        {
            row("Arrive");
            if (ValueOfKey("##Arrive", key.m_arriveTangent).changed)
            {
                apply();
            }
        }
        if (hasTangent(selected, 1.0f))
        {
            row("Leave");
            if (ValueOfKey("##Leave", key.m_leaveTangent).changed)
            {
                apply();
            }
        }
        row("Mode");
        constexpr const char* kModes[] = {"Step", "Linear", "Smooth"};
        std::optional<std::size_t> mode = static_cast<std::size_t>(key.m_interpolation);
        if (ComboField("##Mode", mode, kModes).changed && mode)
        {
            key.m_interpolation = static_cast<core::CurveInterpolation>(*mode);
            apply();
        }
        ImGui::BeginDisabled(keys.size() <= 1);
        if (Button("Delete Key"))
        {
            remove(selected);
        }
        ImGui::EndDisabled();
    }
    ImGui::EndGroup();
    const bool isActive = ImGui::IsItemActive();

    storage->SetInt(selectedKey, selected + 1);
    storage->SetInt(componentKey, component);
    storage->SetInt(dragKey, drag);
    storage->SetFloat(startKey, plot.range.start);
    storage->SetFloat(endKey, plot.range.end);
    storage->SetFloat(bottomKey, plot.range.bottom);
    storage->SetFloat(topKey, plot.range.top);
    ImGui::PopID();
    return tracker.Finish(drag != DragNothing || isActive, isChanged);
}

template <core::CurveParamValue T>
void CurveField::DrawPreview(ImDrawList& drawList, const ImVec2& min, const ImVec2& max,
                             const core::ParameterCurve<T>& curve)
{
    const EditorTheme& theme = EditorTheme::Get();
    const EditorPalette& palette = theme.GetPalette();
    const float rounding = ImGui::GetStyle().FrameRounding;
    const Plot plot{{min.x + 2.0f, min.y + 2.0f}, {max.x - 2.0f, max.y - 2.0f}, Fit(curve)};
    drawList.AddRectFilled(min, max, ImGui::ColorConvertFloat4ToU32(palette.frameBg), rounding);
    drawList.PushClipRect(min, max, true);
    const float zero = plot.ToScreen(plot.range.start, 0.0f).y;
    drawList.AddLine({min.x, zero}, {max.x, zero}, ImGui::ColorConvertFloat4ToU32(palette.borderStrong));
    DrawLines(drawList, plot, curve, 1.6f * theme.GetScale());
    drawList.PopClipRect();
    drawList.AddRect(min, max, ImGui::ColorConvertFloat4ToU32(palette.border), rounding);
}

template EditResult CurveField::Draw(const char*, core::ParameterCurve<float>&, const ImVec2&);
template EditResult CurveField::Draw(const char*, core::ParameterCurve<glm::vec2>&, const ImVec2&);
template EditResult CurveField::Draw(const char*, core::ParameterCurve<glm::vec3>&, const ImVec2&);
template EditResult CurveField::Draw(const char*, core::ParameterCurve<glm::vec4>&, const ImVec2&);
template void CurveField::DrawPreview(ImDrawList&, const ImVec2&, const ImVec2&, const core::ParameterCurve<float>&);
template void CurveField::DrawPreview(ImDrawList&, const ImVec2&, const ImVec2&,
                                      const core::ParameterCurve<glm::vec2>&);
template void CurveField::DrawPreview(ImDrawList&, const ImVec2&, const ImVec2&,
                                      const core::ParameterCurve<glm::vec3>&);
template void CurveField::DrawPreview(ImDrawList&, const ImVec2&, const ImVec2&,
                                      const core::ParameterCurve<glm::vec4>&);

} // namespace reality::editorui
