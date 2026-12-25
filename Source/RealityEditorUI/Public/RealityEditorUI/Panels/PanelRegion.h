#pragma once

#include <cstddef>
#include <cstdint>

namespace reality::editorui
{

// Where a panel is docked until the user moves it. The scene is in the center, which is not a region: nothing docks there.
enum class PanelRegion : std::uint8_t
{
    RightTop, // The right column has the whole height.
    RightBottom,
    Bottom, // Only under the center.
    Left, // Not used by the default layout. It does not exist while no panel asks for it.
    Count,
};

inline constexpr std::size_t kPanelRegionCount = static_cast<std::size_t>(PanelRegion::Count);

} // namespace reality::editorui
