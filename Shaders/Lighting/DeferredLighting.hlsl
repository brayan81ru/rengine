// Adds the light that reaches the G-buffer to the color of the scene: renderer::LightingPass. mainVS is the one of every
// shading model, and mainPS lights the standard one, of Core_PBR.
#include "Lighting/DeferredLighting.hlsli"

// At infinity, so that the test of depth, Less, rejects the pixels without geometry, whose depth is also 0.
FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    const LitPixel pixel = LoadLitPixel(input);
    // The alpha of the target stays.
    return float4(ShadeSurface(g_View, pixel.surface, pixel.fragment, pixel.sunVisibility, 0.0), 0.0);
}
