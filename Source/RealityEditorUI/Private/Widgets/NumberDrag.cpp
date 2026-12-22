#include "NumberDrag.h"

#include "FieldDrawing.h"

#include <imgui_internal.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstdio>
#include <cstring>
#include <type_traits>

namespace reality::editorui
{
namespace
{

// Whether the user has typed a number in the text input of the drag id in this frame.
bool HasTypedNumber(ImGuiID id) noexcept
{
    const ImGuiInputTextState* const state = ImGui::GetInputTextState(id);
    return state != nullptr && state->EditedThisFrame && state->TextA.Data != nullptr
           && std::strpbrk(state->TextA.Data, "0123456789") != nullptr;
}

// The integer that starts text, saturated to the limits. Dear ImGui reads it with sscanf, which wraps around what does
// not fit: "3000000000" would give a negative int32 and "-1" the maximum of an unsigned type.
template <std::integral T>
bool ParseInteger(const char* text, int base, const NumericFieldDesc<T>& desc, T& result) noexcept
{
    while (*text == ' ' || *text == '\t' || *text == '+')
    {
        ++text;
    }
    const bool isNegative = *text == '-';
    if constexpr (std::is_unsigned_v<T>)
    {
        if (isNegative && text[1] >= '0' && text[1] <= '9')
        {
            result = desc.minimum;
            return true;
        }
    }
    T parsed{};
    const std::errc error = std::from_chars(text, text + std::strlen(text), parsed, base).ec;
    if (error == std::errc::invalid_argument)
    {
        return false;
    }
    if (error == std::errc::result_out_of_range)
    {
        parsed = isNegative ? desc.minimum : desc.maximum;
    }
    result = std::clamp(parsed, desc.minimum, desc.maximum);
    return true;
}

} // namespace

template <NumericValue T>
bool DragNumber(const char* strId, T& value, const NumericFieldDesc<T>& desc, bool isMixed, bool wasEditing)
{
    ImGuiContext& context = *ImGui::GetCurrentContext();
    ImGuiIO& io = ImGui::GetIO();
    const ImGuiID id = ImGui::GetID(strId);
    // A drag is not left with Escape on its own; a text input is, by itself.
    if (wasEditing && ImGui::GetActiveID() == id && !ImGui::TempInputIsActive(id)
        && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        ImGui::ClearActiveID();
    }
    const bool isTyping = ImGui::TempInputIsActive(id);
    if (!isTyping)
    {
        // Dear ImGui centers the value: its text is hidden and drawn again at the left.
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    }

    constexpr ImGuiDataType type = GetImGuiDataType<T>();
    const float speed = desc.step > 0.0f ? desc.step : std::is_floating_point_v<T> ? 0.01f : 1.0f;
    const bool wasClickToType = io.ConfigDragClickToInputText;
    io.ConfigDragClickToInputText = true;
    // A copy, so that the parameter is only written by the user.
    T edited = value;
    // nullptr is the one of the integers for them; Dear ImGui would give six decimals to a double.
    const char* const format = desc.format != nullptr       ? desc.format
                               : std::is_floating_point_v<T> ? "%.3f"
                                                             : ImGui::DataTypeGetInfo(type)->PrintFmt;
    // Without ImGuiSliderFlags_AlwaysClamp a typed value is not clamped by Dear ImGui: it is done below, after
    // rejecting what is not finite, which would otherwise become a limit.
    bool isChanged = ImGui::DragScalar(strId, type, &edited, speed, &desc.minimum, &desc.maximum, format);
    io.ConfigDragClickToInputText = wasClickToType;
    if (!isTyping)
    {
        ImGui::PopStyleColor();
    }

    bool isTypedInteger = false;
    if constexpr (std::is_integral_v<T>)
    {
        const ImGuiInputTextState* const state = ImGui::GetInputTextState(id);
        // In every frame once the text is edited, not only in that of the key: Dear ImGui reads it again in each one.
        if ((isTyping || ImGui::TempInputIsActive(id)) && state != nullptr && state->EditedBefore)
        {
            const int base = std::strpbrk(format, "xX") != nullptr ? 16 : 10;
            edited = value;
            isChanged = ParseInteger(state->TextA.Data, base, desc, edited);
            isTypedInteger = isChanged && state->EditedThisFrame;
        }
    }

    isChanged = isChanged && std::memcmp(&edited, &value, sizeof(T)) != 0;
    if constexpr (std::is_floating_point_v<T>)
    {
        isChanged = isChanged && std::isfinite(edited);
    }
    if (isChanged)
    {
        value = std::clamp(edited, desc.minimum, desc.maximum);
    }
    else if (isMixed && ImGui::TempInputIsActive(id)
             && (std::is_integral_v<T> ? isTypedInteger : HasTypedNumber(id)))
    {
        // The value of the active object may be typed to give it to all of them.
        isChanged = true;
    }

    // Nothing is left to apply later: the value was written while it was typed.
    if (ImGui::GetActiveID() != id && context.InputTextDeactivatedState.ID == id)
    {
        context.InputTextDeactivatedState.ID = 0;
    }

    if (!ImGui::TempInputIsActive(id) && ImGui::IsItemVisible())
    {
        char text[128];
        if (isMixed && ImGui::GetActiveID() != id)
        {
            std::snprintf(text, sizeof(text), "%s", kMixedText);
        }
        else
        {
            const int length = ImGui::DataTypeFormatString(text, static_cast<int>(sizeof(text)), type, &value, format);
            if (desc.unit != nullptr)
            {
                std::snprintf(text + length, sizeof(text) - static_cast<std::size_t>(length), " %s", desc.unit);
            }
        }
        DrawFieldText(*ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), text);
    }
    return isChanged;
}

#define REALITY_INSTANCE(T) \
    template bool DragNumber<T>(const char*, T&, const NumericFieldDesc<T>&, bool, bool);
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
