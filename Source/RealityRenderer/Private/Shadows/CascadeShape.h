#pragma once

namespace reality::renderer
{

// What a cascade covers, wherever it is. It only depends on the settings, never on the camera: so its texels always have
// the same size. Meters. See CascadeLayout::MakeShapes.
struct CascadeShape
{
    // Of the sphere around the camera that uses this cascade: the enclosing sphere of what the camera can see up to that
    // distance, in any direction.
    double radius = 0.0;
    double guard = 0.0; // How far of the center of the map the camera may be, in each axis of the light.
    double halfExtent = 0.0; // Half of the side of the map: radius + guard + the border for the filter.
    double texelSize = 0.0; // 2 * halfExtent / resolution.

    bool operator==(const CascadeShape&) const = default;
};

} // namespace reality::renderer
