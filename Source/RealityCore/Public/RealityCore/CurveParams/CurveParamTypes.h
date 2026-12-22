#pragma once

namespace reality::core
{

class TypeRegistry;

class CurveParamTypes
{
public:
    CurveParamTypes() = delete;

    // Registers "CurveInterpolation", "CurveExtrapolation", "CurveKeyFloat", "CurveKeyVec2" to "CurveKeyVec4",
    // "CurveFloat", "CurveVec2" to "CurveVec4" and "ColorGradient". The names are stored in files.
    // Call it once for each registry, before Freeze and before the types that contain curves.
    static void Register(TypeRegistry& registry);
};

} // namespace reality::core
