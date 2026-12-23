#pragma once

#include "SceneEntities.h"

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// Copies the CVars of the light and the exposure to the components of the scene, so that they can change while it
// runs. The values are physical, as in Filament: a sunny day with its sunny 16 exposure, and a night with that of a dark
// street, where the point and spot lights are seen.
//
// - sys.Sandbox.Night: which of the two. Defaults to false.
// - sys.Sandbox.Sun.Illuminance: lux.
// - sys.Sandbox.Sun.Azimuth: degrees from +Z, behind the initial camera, towards +X, its right.
// - sys.Sandbox.Sun.Elevation: degrees above the horizon.
// - sys.Sandbox.Sky.Intensity: cd/m2 of a texel of value 1 of the sky.
// - sys.Sandbox.Camera.Aperture (f-stops), .ShutterSpeed (1/s), .Sensitivity (ISO).
// - sys.Sandbox.Night.Sun.Illuminance, .Sky.Intensity, .Camera.Aperture, .Camera.ShutterSpeed, .Camera.Sensitivity:
//   the same, at night.
class SceneSettings
{
public:
    SceneSettings() = delete;

    // Does not allocate.
    static void Apply(engine::World& world, const SceneEntities& entities);

    // Adds degrees to sys.Sandbox.Sun.Azimuth and .Elevation, the second one from -5 to 90.
    static void MoveSun(float azimuth, float elevation);

    // Changes sys.Sandbox.Night.
    static void ToggleNight();
};

} // namespace reality::sandbox
