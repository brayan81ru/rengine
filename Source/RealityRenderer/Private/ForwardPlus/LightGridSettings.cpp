#include "ForwardPlus/LightGridSettings.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>
#include <limits>

namespace reality::renderer
{
namespace
{

core::CVar<bool> CVarLights("r.ForwardPlus.Lights", true, "Draws the light of the point and spot lights.");
core::CVar<std::int32_t> CVarTileSize("r.ForwardPlus.TileSize", 64,
                                      "Pixels of the side of a cell of the grid of lights, from 16 to 256.",
                                      core::CVarFlags::None, {.m_min = 16, .m_max = 256, .m_unit = "px"});
core::CVar<std::int32_t> CVarSlices("r.ForwardPlus.Slices", 24,
                                    "Cells of the grid of lights along the view direction, from 1 to 64.",
                                    core::CVarFlags::None, {.m_min = 1, .m_max = 64});
core::CVar<float> CVarMaxDistance("r.ForwardPlus.MaxDistance", 500.0f,
                                  "Meters at which the last slice of the grid of lights starts, at least 1. It goes on "
                                  "to infinity.", core::CVarFlags::None, {.m_min = 1, .m_unit = "m"});

} // namespace

LightGridSettings LightGridSettings::FromCVars()
{
    LightGridSettings settings;
    settings.isEnabled = CVarLights.Get();
    settings.tileSize = static_cast<std::uint32_t>(std::clamp(CVarTileSize.Get(), 16, 256));
    settings.sliceCount = static_cast<std::uint32_t>(std::clamp(CVarSlices.Get(), 1, 64));
    // In this order, NaN is the minimum.
    settings.maxDistance = std::min(std::max(1.0f, CVarMaxDistance.Get()), std::numeric_limits<float>::max());
    return settings;
}

} // namespace reality::renderer
