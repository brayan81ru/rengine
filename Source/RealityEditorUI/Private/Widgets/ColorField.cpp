#include <RealityEditorUI/Widgets/ColorField.h>

#include "EditTracker.h"
#include "FieldDrawing.h"

#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace reality::editorui
{
namespace
{

// The transfer functions of sRGB (IEC 61966-2-1). Values above 1 follow the same curve.
float LinearToSrgb(float value) noexcept
{
    return value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
}

float SrgbToLinear(float value) noexcept
{
    return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

int ToByte(float value) noexcept
{
    // Written so that a NaN gives 0.
    return value > 0.0f ? static_cast<int>(std::min(value, 1.0f) * 255.0f + 0.5f) : 0;
}

// The layout of the previous editor of the author (C) Brayan Rivas: a swatch, its code and a picker in a popup.
EditResult EditColor(const char* id, float* value, bool hasAlpha, bool isHdr, bool isMixed)
{
    const int count = hasAlpha ? 4 : 3;
    float shown[4] = {LinearToSrgb(value[0]), LinearToSrgb(value[1]), LinearToSrgb(value[2]),
                      hasAlpha ? value[3] : 1.0f};

    ImGui::PushID(id);
    EditTracker tracker(ImGui::GetID("##Value"));
    ImGuiColorEditFlags common = hasAlpha ? ImGuiColorEditFlags_None : ImGuiColorEditFlags_NoAlpha;
    if (isHdr)
    {
        common |= ImGuiColorEditFlags_HDR | ImGuiColorEditFlags_Float;
    }

    ImGui::BeginGroup();
    const float side = ImGui::GetFrameHeight();
    if (ImGui::ColorButton("##Swatch", ImVec4(shown[0], shown[1], shown[2], shown[3]),
                           common | ImGuiColorEditFlags_NoDragDrop
                               | (isMixed ? ImGuiColorEditFlags_NoTooltip : ImGuiColorEditFlags_None),
                           ImVec2(side, side)))
    {
        ImGui::OpenPopup("##Picker");
    }
    if (isMixed && ImGui::IsItemVisible())
    {
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImGui::GetWindowDrawList()->AddRectFilled(min, max, ImGui::GetColorU32(ImGuiCol_FrameBg),
                                                  ImGui::GetStyle().FrameRounding);
        DrawFieldText(*ImGui::GetWindowDrawList(), min, max, kMixedText);
    }
    ImGui::SameLine();
    char code[16];
    if (isMixed)
    {
        std::snprintf(code, sizeof(code), "%s", kMixedText);
    }
    else if (hasAlpha)
    {
        std::snprintf(code, sizeof(code), "#%02X%02X%02X%02X", ToByte(shown[0]), ToByte(shown[1]), ToByte(shown[2]),
                      ToByte(shown[3]));
    }
    else
    {
        std::snprintf(code, sizeof(code), "#%02X%02X%02X", ToByte(shown[0]), ToByte(shown[1]), ToByte(shown[2]));
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(code);
    ImGui::EndGroup();

    bool isChanged = false;
    bool isOpen = ImGui::BeginPopup("##Picker");
    if (isOpen)
    {
        float edited[4] = {shown[0], shown[1], shown[2], shown[3]};
        const ImGuiColorEditFlags flags = common | ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_InputRGB
                                          | ImGuiColorEditFlags_NoSidePreview
                                          | (hasAlpha ? ImGuiColorEditFlags_AlphaBar : ImGuiColorEditFlags_None);
        if (ImGui::ColorPicker4("##Color", edited, flags))
        {
            for (int channel = 0; channel < count; ++channel)
            {
                float result = value[channel];
                // Only what the user moved is converted back, so the rest keeps its bits.
                if (std::memcmp(&edited[channel], &shown[channel], sizeof(float)) != 0
                    && std::isfinite(edited[channel]))
                {
                    result = channel < 3 ? SrgbToLinear(edited[channel]) : edited[channel];
                }
                if (!isHdr)
                {
                    result = std::clamp(result, 0.0f, 1.0f);
                }
                isChanged |= std::memcmp(&result, &value[channel], sizeof(float)) != 0;
                value[channel] = result;
            }
            isChanged |= isMixed;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            ImGui::CloseCurrentPopup();
            isOpen = false;
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();

    // From the first change until the picker is closed.
    const bool isEditing = isOpen && (tracker.WasEditing() || isChanged);
    return tracker.Finish(isEditing, isChanged, static_cast<std::uint8_t>((1u << count) - 1u));
}

} // namespace

EditResult ColorField(const char* id, glm::vec3& value, bool isHdr, bool isMixed)
{
    return EditColor(id, &value.x, false, isHdr, isMixed);
}

EditResult ColorField(const char* id, glm::vec4& value, bool isHdr, bool isMixed)
{
    return EditColor(id, &value.x, true, isHdr, isMixed);
}

} // namespace reality::editorui
