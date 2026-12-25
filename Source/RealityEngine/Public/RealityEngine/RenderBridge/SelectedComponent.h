#pragma once

#include <cstdint>

namespace reality::engine
{

// Marks an entity whose mesh is drawn with the outline of the selection. Its children are not selected with it.
//
// It is never saved: it belongs to the tool that selects, not to the scene. Threads: see World.
struct SelectedComponent
{
    std::uint32_t m_color = 0; // renderer::MeshProxy::outlineColor.
};

} // namespace reality::engine
