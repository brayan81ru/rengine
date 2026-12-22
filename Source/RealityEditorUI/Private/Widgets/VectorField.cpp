#include <RealityEditorUI/Widgets/VectorField.h>

#include "EditTracker.h"
#include "NumberDrag.h"

#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <optional>

namespace reality::editorui
{
namespace
{

// The proportions of the previous editor of the author (C) Brayan Rivas.
constexpr float kLetterSize = 0.78f;
constexpr float kLetterGap = 2.0f;
constexpr float kMinimumComponent = 24.0f;
constexpr float kMinimumComponentOfFour = 20.0f;
constexpr float kLetterShare = 0.22f;
constexpr float kMinimumLetter = 8.0f;

// The letter of the axis, outside of the frame of its number.
void DrawAxisLetter(const char* letter, const ImVec4& color, float width)
{
    const float height = ImGui::GetFrameHeight();
    const ImVec2 min = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(width, height));
    const float size = ImGui::GetFontSize() * kLetterSize;
    const ImVec2 text = ImGui::GetFont()->CalcTextSizeA(size, width * 4.0f, 0.0f, letter);
    ImGui::GetWindowDrawList()->AddText(
        ImGui::GetFont(), size, ImVec2(min.x + (width - text.x) * 0.5f, min.y + (height - text.y) * 0.5f),
        ImGui::GetColorU32(color), letter);
}

} // namespace

template <glm::length_t Size, NumericValue T>
EditResult VectorField(const char* id, glm::vec<Size, T, glm::defaultp>& value, const NumericFieldDesc<T>& desc,
                       std::uint8_t mixedComponents)
{
    constexpr std::array<const char*, 4> letters{"X", "Y", "Z", "W"};
    const EditorTheme& theme = EditorTheme::Get();
    const EditorPalette& palette = theme.GetPalette();
    const std::array<ImVec4, 4> colors{palette.axisX, palette.axisY, palette.axisZ, palette.textMuted};
    const float scale = theme.GetScale();

    ImGui::PushID(id);
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float minimum = (Size == 4 ? kMinimumComponentOfFour : kMinimumComponent) * scale;
    const float width = std::max((ImGui::CalcItemWidth() - spacing * static_cast<float>(Size - 1))
                                     / static_cast<float>(Size),
                                 minimum);
    const float letterWidth = std::min(theme.GetMetrics().axisPrefixWidth,
                                       std::max(width * kLetterShare, kMinimumLetter * scale));
    const float numberWidth = std::max(width - letterWidth - kLetterGap * scale, kMinimumLetter * scale);

    std::array<std::optional<EditTracker>, Size> trackers;
    std::array<ImGuiID, Size> ids{};
    std::array<bool, Size> changed{};
    ImGui::BeginGroup();
    for (glm::length_t component = 0; component < Size; ++component)
    {
        const auto index = static_cast<std::size_t>(component);
        ImGui::PushID(static_cast<int>(component));
        if (component > 0)
        {
            ImGui::SameLine(0.0f, spacing);
        }
        DrawAxisLetter(letters[index], colors[index], letterWidth);
        ImGui::SameLine(0.0f, kLetterGap * scale);
        ids[index] = ImGui::GetID("##Axis");
        trackers[index].emplace(ids[index]);
        ImGui::SetNextItemWidth(numberWidth);
        const bool isMixed = (mixedComponents & (1u << component)) != 0;
        changed[index] = DragNumber("##Axis", value[component], desc, isMixed, trackers[index]->WasEditing());
        ImGui::PopID();
    }
    ImGui::EndGroup();

    // Once all are submitted: with Tab, the next axis takes the focus after the previous one was drawn, and the two
    // events must be of the same frame.
    EditResult result;
    const ImGuiID active = ImGui::GetActiveID();
    for (std::size_t index = 0; index < ids.size(); ++index)
    {
        EditTracker::Merge(result, trackers[index]->Finish(active == ids[index], changed[index],
                                                           static_cast<std::uint8_t>(1u << index)));
    }
    ImGui::PopID();
    return result;
}

#define REALITY_INSTANCE(Size, T)                                                                 \
    template EditResult VectorField<Size, T>(const char*, glm::vec<Size, T, glm::defaultp>&,     \
                                             const NumericFieldDesc<T>&, std::uint8_t);
REALITY_INSTANCE(2, float)
REALITY_INSTANCE(3, float)
REALITY_INSTANCE(4, float)
REALITY_INSTANCE(2, double)
REALITY_INSTANCE(3, double)
REALITY_INSTANCE(4, double)
REALITY_INSTANCE(2, std::int32_t)
REALITY_INSTANCE(3, std::int32_t)
REALITY_INSTANCE(4, std::int32_t)
#undef REALITY_INSTANCE

} // namespace reality::editorui
