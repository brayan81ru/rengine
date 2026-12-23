// The shading model of the shader base of this folder: the color as it is, without light nor exposure.
#include "Lighting/DeferredLighting.hlsli"

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    return float4(LoadLitPixel(input).surface.baseColor, 0.0);
}
