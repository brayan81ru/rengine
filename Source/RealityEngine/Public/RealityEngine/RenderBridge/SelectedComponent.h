#pragma once

namespace reality::engine
{

// Marks an entity whose mesh is drawn with the outline of the selection. Its children are not selected with it.
//
// It has no data and is never saved: it belongs to the tool that selects, not to the scene. Threads: see World.
struct SelectedComponent
{
};

} // namespace reality::engine
