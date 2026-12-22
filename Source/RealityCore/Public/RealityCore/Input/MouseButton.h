#pragma once

#include <cstddef>
#include <cstdint>

namespace reality::core
{

// Scripts and saved bindings use the values: add new buttons only at the end, before Count.
enum class MouseButton : std::uint8_t
{
    Left = 0,
    Right,
    Middle,
    // Side buttons. The first two are usually "back" and "forward".
    Extra1,
    Extra2,
    Extra3,
    Extra4,
    Extra5,

    // Number of values, not a button.
    Count,
};

inline constexpr std::size_t kMouseButtonCount = static_cast<std::size_t>(MouseButton::Count);

} // namespace reality::core
