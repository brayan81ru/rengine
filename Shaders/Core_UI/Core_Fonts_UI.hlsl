// The text of renderer::UiPass, from the multi-channel distance fields of core::FontFormat.
// Source: Chlumsky, Sloup and Simecek, "Improved Corners with Multi-Channel Signed Distance Fields", CGF 37(1), 2018.
#include "Core_UI/Ui.hlsli"

UiVaryings mainVS(uint vertex : SV_VertexID, uint instance : SV_InstanceID)
{
    return MakeUiVertex(vertex, instance);
}

float Median(float3 value)
{
    return max(min(value.r, value.g), min(max(value.r, value.g), value.b));
}

float4 mainPS(UiVaryings input) : SV_Target0
{
    const UiQuadData quad = g_Quads[input.quad];
    const float3 field = BINDLESS_TEXTURE_2D(quad.texture).Sample(g_UiSamplers[UI_FILTER_LINEAR], input.uv).rgb;
    // Pixels from the edge, positive inside. The edge covers one pixel. With a range under one, there would not be
    // enough of it to reach 0 and 1.
    const float distance = (Median(field) - 0.5) * max(quad.distanceRange, 1.0);
    float4 color = quad.color;
    color.a *= saturate(distance + 0.5);
    return FinishUi(color, input.position.xy, quad.clip);
}
