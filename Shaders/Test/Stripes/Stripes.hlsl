// A material shader registered only by the tests of the renderer, on the shader base Core_PBR: it emits a color, in
// vertical stripes of the first texture coordinates with MATERIAL_STRIPES.
#include "Core_PBR/ShaderBase.hlsli"
#include "Test/Stripes/MaterialParameters.hlsli"

void EvaluateMaterial(MaterialInput input, MaterialParameters parameters, inout MaterialSurface surface)
{
    surface.baseColor = 0.0;
    surface.reflectance = 0.0;
    surface.emission = parameters.Emission * SampleMaterialTexture(parameters.Mask, input.texCoords).rgb;
    surface.opacity = parameters.Opacity;
#if MATERIAL_STRIPES
    surface.opacity *= frac(input.texCoords.x * parameters.StripeCount) < 0.5 ? 1.0 : 0.0;
#endif
}

#include "Material/SurfacePasses.hlsli"
