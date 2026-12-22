#include <RealityEditorUI/Widgets/NumericField.h>

#include "EditTracker.h"
#include "NumberDrag.h"

#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cstring>

namespace reality::editorui
{
namespace
{

// The layout of the slider and its number: the values of the previous editor of the author (C) Brayan Rivas.
constexpr float kMinimumWidthWithSlider = 88.0f;
constexpr float kMinimumTrack = 36.0f;
constexpr float kNumberShare = 0.28f;
// The number is sized in text units: the widest common value has nine characters ("30000.000").
constexpr float kNumberMinimumEm = 3.5f;
constexpr float kNumberMaximumEm = 5.2f;

} // namespace

template <NumericValue T>
EditResult NumericField(const char* id, T& value, const NumericFieldDesc<T>& desc, bool isMixed)
{
    ImGui::PushID(id);
    const float width = ImGui::CalcItemWidth();
    const ImGuiID numberId = ImGui::GetID("##Value");
    const ImGuiID sliderId = ImGui::GetID("##Track");
    EditTracker tracker(numberId);

    float track = 0.0f;
    float numberWidth = width;
    const T low = desc.softMinimum ? std::max(*desc.softMinimum, desc.minimum) : desc.minimum;
    const T high = desc.softMaximum ? std::min(*desc.softMaximum, desc.maximum) : desc.maximum;
    const float scale = EditorTheme::Get().GetScale();
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    if (desc.softMinimum && desc.softMaximum && low < high && width >= kMinimumWidthWithSlider * scale)
    {
        const float em = ImGui::GetFontSize();
        const float number = std::clamp(width * kNumberShare, em * kNumberMinimumEm, em * kNumberMaximumEm);
        if (width - number - spacing >= kMinimumTrack * scale)
        {
            track = width - number - spacing;
            numberWidth = number;
        }
    }

    bool isChanged = false;
    ImGui::BeginGroup();
    if (track > 0.0f)
    {
        if (tracker.WasEditing() && ImGui::GetActiveID() == sliderId && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            ImGui::ClearActiveID();
        }
        T edited = value;
        ImGui::SetNextItemWidth(track);
        const ImGuiSliderFlags flags =
            ImGuiSliderFlags_NoInput | (desc.isLogarithmic ? ImGuiSliderFlags_Logarithmic : ImGuiSliderFlags_None);
        // An empty format: the number is at its side. Without it the slider does not round either.
        if (ImGui::SliderScalar("##Track", GetImGuiDataType<T>(), &edited, &low, &high, "", flags)
            && std::memcmp(&edited, &value, sizeof(T)) != 0)
        {
            value = std::clamp(edited, desc.minimum, desc.maximum);
            isChanged = true;
        }
        ImGui::SameLine(0.0f, spacing);
    }
    ImGui::SetNextItemWidth(numberWidth);
    isChanged |= DragNumber("##Value", value, desc, isMixed, tracker.WasEditing());
    ImGui::EndGroup();
    ImGui::PopID();

    const ImGuiID active = ImGui::GetActiveID();
    return tracker.Finish(active != 0 && (active == numberId || active == sliderId), isChanged);
}

#define REALITY_INSTANCE(T) \
    template EditResult NumericField<T>(const char*, T&, const NumericFieldDesc<T>&, bool);
REALITY_INSTANCE(std::int8_t)
REALITY_INSTANCE(std::uint8_t)
REALITY_INSTANCE(std::int16_t)
REALITY_INSTANCE(std::uint16_t)
REALITY_INSTANCE(std::int32_t)
REALITY_INSTANCE(std::uint32_t)
REALITY_INSTANCE(std::int64_t)
REALITY_INSTANCE(std::uint64_t)
REALITY_INSTANCE(float)
REALITY_INSTANCE(double)
#undef REALITY_INSTANCE

} // namespace reality::editorui
