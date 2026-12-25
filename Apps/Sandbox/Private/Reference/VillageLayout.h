#pragma once

namespace reality::sandbox
{

// The streets of the village, in meters: the main one goes along -Z and the other one along X. For VillageBuilder, which
// generates the scene, and VillageCrowd, who walks in it.
struct VillageLayout
{
    static constexpr double kStreetHalfWidth = 4.0;
    static constexpr double kStreetStart = 24.0;
    static constexpr double kStreetEnd = -136.0;
    static constexpr double kCrossing = -60.0; // Z of the middle of the other street.
    static constexpr double kCrossHalfLength = 72.0;
    static constexpr double kWindmillX = -22.0;
    static constexpr double kWindmillZ = -112.0;
};

} // namespace reality::sandbox
