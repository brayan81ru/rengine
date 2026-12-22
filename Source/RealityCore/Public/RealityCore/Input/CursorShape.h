#pragma once

#include <cstdint>

namespace reality::core
{

// The image of the mouse while CursorMode is Normal. Scripts use the values: add new shapes only at the end.
enum class CursorShape : std::uint8_t
{
    Arrow = 0,
    Text,
    Hand,
    ResizeAll,
    ResizeHorizontal, // Left and right.
    ResizeVertical,
    ResizeDiagonalUp, // From the bottom left to the top right.
    ResizeDiagonalDown,
    NotAllowed,
    Count,
};

} // namespace reality::core
