// A material shader registered only by the tests of the renderer, on the shader base of this folder.
#include "Test/Flat/ShaderBase.hlsli"
#include "Test/Flat/MaterialParameters.hlsli"

void EvaluateMaterial(MaterialInput input, MaterialParameters parameters, inout MaterialSurface surface)
{
    surface.color = parameters.Color;
    surface.opacity = parameters.Opacity;
}

#include "Material/SurfacePasses.hlsli"
