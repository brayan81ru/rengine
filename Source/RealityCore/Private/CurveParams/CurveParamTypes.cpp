#include <RealityCore/CurveParams/CurveParamTypes.h>

#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityCore/CurveParams/CurveExtrapolation.h>
#include <RealityCore/CurveParams/CurveInterpolation.h>
#include <RealityCore/CurveParams/ParameterCurve.h>
#include <RealityCore/Reflection/EnumBuilder.h>

namespace reality::core
{

void CurveParamTypes::Register(TypeRegistry& registry)
{
    EnumBuilder<CurveInterpolation>(registry, "CurveInterpolation")
        .Value("Constant", CurveInterpolation::Constant)
        .Value("Linear", CurveInterpolation::Linear)
        .Value("Cubic", CurveInterpolation::Cubic);
    EnumBuilder<CurveExtrapolation>(registry, "CurveExtrapolation")
        .Value("Clamp", CurveExtrapolation::Clamp)
        .Value("Repeat", CurveExtrapolation::Repeat)
        .Value("Mirror", CurveExtrapolation::Mirror);

    ParameterCurve<float>::RegisterType(registry, "CurveKeyFloat", "CurveFloat");
    ParameterCurve<glm::vec2>::RegisterType(registry, "CurveKeyVec2", "CurveVec2");
    ParameterCurve<glm::vec3>::RegisterType(registry, "CurveKeyVec3", "CurveVec3");
    ParameterCurve<glm::vec4>::RegisterType(registry, "CurveKeyVec4", "CurveVec4");
    ColorGradient::RegisterType(registry);
}

} // namespace reality::core
