#pragma once

#include "Shadows/CascadePlacement.h"
#include "Shadows/TexelRect.h"

namespace reality::renderer
{

// What a cascade needs in a frame. See CascadeCache.
struct CascadeWork
{
    CascadePlacement placement; // Of the map that is read in this frame.
    bool isDrawingStatic = false; // The map of what does not move has to be cleared and drawn.
    // Something that moves may be in it: what moves is drawn over a copy of the static map, and the copy is read. Otherwise
    // the static map is read as it is.
    bool isDrawingMovable = false;
    // Of that copy, what is not like the static map, because the last time something was drawn there: it has to be copied
    // before drawing. Everything, if the static map has been drawn since then. Only with isDrawingMovable.
    TexelRect restored;
    TexelRect drawn; // Where what moves is, in that copy. Only with isDrawingMovable.
};

} // namespace reality::renderer
