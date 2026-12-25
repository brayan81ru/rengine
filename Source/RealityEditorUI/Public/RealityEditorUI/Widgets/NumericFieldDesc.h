#pragma once

#include <RealityEditorUI/Widgets/NumericValue.h>

#include <limits>
#include <optional>

namespace reality::editorui
{

// The members match the metadata of the properties of the same name (Ticket E.7).
template <NumericValue T>
struct NumericFieldDesc
{
    // The value never leaves them, also when typed. minimum <= maximum.
    T minimum = std::numeric_limits<T>::lowest();
    T maximum = std::numeric_limits<T>::max();

    // With both, the field also has a slider that goes from one to the other, inside [minimum, maximum]; the number still
    // accepts the rest. Dear ImGui limits a slider to half the range of T (asserted).
    std::optional<T> softMinimum{};
    std::optional<T> softMaximum{};

    float step = 0.0f; // For each pixel of a drag. 0: 0.01 for float and double, 1 for the integers.
    const char* format = nullptr; // Of printf, for T. nullptr: "%.3f", or the one of the integers.
    const char* unit = nullptr; // After the number, "m" for example. Not part of what is typed. UTF-8.
    bool isLogarithmic = false; // The slider. Only with softMinimum.
};

} // namespace reality::editorui
