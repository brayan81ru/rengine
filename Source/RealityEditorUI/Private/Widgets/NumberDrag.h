#pragma once

#include <RealityEditorUI/Widgets/NumericFieldDesc.h>

#include <imgui.h>

#include <concepts>
#include <type_traits>

namespace reality::editorui
{

// The number of NumericField and of each component of VectorField: the drag of Dear ImGui, which a click turns into a
// text input, with its value drawn at the left. The item takes the id of strId; its width is the next one of Dear ImGui.
// wasEditing: of its EditTracker, so that Escape also leaves a drag.
template <NumericValue T>
bool DragNumber(const char* strId, T& value, const NumericFieldDesc<T>& desc, bool isMixed, bool wasEditing);

template <NumericValue T>
constexpr ImGuiDataType GetImGuiDataType() noexcept
{
    if constexpr (std::same_as<T, float>)
    {
        return ImGuiDataType_Float;
    }
    else if constexpr (std::same_as<T, double>)
    {
        return ImGuiDataType_Double;
    }
    else if constexpr (std::is_signed_v<T>)
    {
        return sizeof(T) == 1   ? ImGuiDataType_S8
               : sizeof(T) == 2 ? ImGuiDataType_S16
               : sizeof(T) == 4 ? ImGuiDataType_S32
                                : ImGuiDataType_S64;
    }
    else
    {
        return sizeof(T) == 1   ? ImGuiDataType_U8
               : sizeof(T) == 2 ? ImGuiDataType_U16
               : sizeof(T) == 4 ? ImGuiDataType_U32
                                : ImGuiDataType_U64;
    }
}

} // namespace reality::editorui
