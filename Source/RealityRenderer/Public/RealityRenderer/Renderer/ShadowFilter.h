#pragma once

#include <cstdint>

namespace reality::renderer
{

// How the edge of a shadow is computed, for every type of light. Value of the CVar r.Shadows.Filter: do not reorder.
enum class ShadowFilter : std::int32_t
{
    Hard = 0, // The four texels around the point, with bilinear weights. No penumbra.
    // The same penumbra everywhere, of r.Shadows.PCF.Radius texels.
    // Source: Reeves, Salesin and Cook, "Rendering Antialiased Shadows with Depth Maps", SIGGRAPH 1987.
    Pcf = 1,
    // The penumbra of the size of the light, which grows with the distance to what casts the shadow.
    // Source: Fernando, "Percentage-Closer Soft Shadows", SIGGRAPH 2005 Sketches.
    Pcss = 2,
    Count
};

} // namespace reality::renderer
