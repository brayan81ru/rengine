#pragma once

#include <cstdint>

namespace reality::renderer
{

// How the exposed luminance becomes a color of the screen. Value of the CVar r.Tonemap.Mode: do not reorder.
enum class TonemapMode : std::int32_t
{
    Linear = 0, // Only clamped to [0, 1]: to compare values with a reference.
    // Khronos PBR Neutral, as PBRNeutralToneMapper of Filament (Apache 2.0): keeps the base colors.
    // Source: https://github.com/KhronosGroup/ToneMapping/tree/main/PBR_Neutral
    PbrNeutral = 1,
    Count
};

} // namespace reality::renderer
