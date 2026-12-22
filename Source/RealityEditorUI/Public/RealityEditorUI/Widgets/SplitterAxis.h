#pragma once

#include <cstdint>

namespace reality::editorui
{

// Of the line of a splitter, not of its movement.
enum class SplitterAxis : std::uint8_t
{
    Vertical = 0, // Between left and right.
    Horizontal, // Between top and bottom.
};

} // namespace reality::editorui
