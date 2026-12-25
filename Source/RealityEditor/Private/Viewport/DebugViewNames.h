#pragma once

#include <RealityRenderer/Renderer/SceneDebugView.h>

#include <array>
#include <cstddef>

namespace reality::editor
{

// The names of the view modes, by the value of renderer::SceneDebugView.
inline constexpr std::array kDebugViewNames{
    "Rendered",      "Base Color",       "World Normal",      "Roughness",        "Metallic",
    "Reflectance",   "Occlusion",        "Emissive",          "Depth",            "Shadow Cascades",
    "Shadow Texels", "Shadow Penumbra",  "Shadow Visibility", "Local Texels",     "Local Penumbra",
    "Local Visibility", "Local Count",   "Shadow Atlas",      "Ray Base Color",   "Ray Depth Error",
    "Ray Motion",
};
static_assert(kDebugViewNames.size() == static_cast<std::size_t>(renderer::SceneDebugView::Count));

} // namespace reality::editor
