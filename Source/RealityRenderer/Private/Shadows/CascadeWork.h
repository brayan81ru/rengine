#pragma once

#include "Shadows/CascadePlacement.h"

namespace reality::renderer
{

// What a cascade needs in a frame. See CascadeCache.
struct CascadeWork
{
    CascadePlacement placement; // Of the map that is read in this frame.
    bool isDrawingStatic = false; // The map of what does not move has to be cleared and drawn.
    // Something that moves may be in it: the static map is copied, what moves is drawn over the copy, and the copy is
    // read. Otherwise the static map is read as it is.
    bool isDrawingMovable = false;
};

} // namespace reality::renderer
