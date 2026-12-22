// The sprites of renderer::UiPass: a texture multiplied by a color, or only the color.
#include "Core_UI/Ui.hlsli"

UiVaryings mainVS(uint vertex : SV_VertexID, uint instance : SV_InstanceID)
{
    return MakeUiVertex(vertex, instance);
}

float4 mainPS(UiVaryings input) : SV_Target0
{
    // The branches depend only on the quad, so the derivatives are valid inside of them.
    const UiQuadData quad = g_Quads[input.quad];
    float4 color = quad.color;
    if (quad.texture != BINDLESS_INVALID_INDEX)
    {
        // Each one with a constant index: samplers do not need to be indexed by something that differs between pixels.
        if (quad.filter == UI_FILTER_NEAREST)
        {
            color *= BINDLESS_TEXTURE_2D(quad.texture).Sample(g_UiSamplers[UI_FILTER_NEAREST], input.uv);
        }
        else
        {
            color *= BINDLESS_TEXTURE_2D(quad.texture).Sample(g_UiSamplers[UI_FILTER_LINEAR], input.uv);
        }
    }
    return FinishUi(color, input.position.xy, quad.clip);
}
