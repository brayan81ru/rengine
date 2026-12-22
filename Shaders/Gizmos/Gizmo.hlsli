// What the two shaders of renderer::GizmoPass share.
#ifndef REALITY_GIZMOS_GIZMO_HLSLI
#define REALITY_GIZMOS_GIZMO_HLSLI

#include "Common/Srgb.hlsli"
#include "Scene/View.hlsli"

// ShaderTypes/GizmoConstants.h, where each field is explained: the build fails if their layouts differ.
struct GizmoConstants
{
    float2 outputExtent;
    float occludedOpacity;
    float depthBias;
    uint isOutputSrgb;
};
[[vk::push_constant]] GizmoConstants g_Constants;

// Binding 1 has the elements of each shader.
[[vk::binding(0, 0)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(2, 0)]] Texture2D<float> g_SceneDepth;

// The values of core::DebugDepthMode.
static const uint DEPTH_MODE_TESTED = 0;
static const uint DEPTH_MODE_ALWAYS = 2;

// The color of a pixel of a primitive. position: SV_Position.xy. depth: of the primitive there.
float4 ShadeGizmo(float4 color, uint depthMode, float2 position, float depth)
{
    if (depthMode != DEPTH_MODE_ALWAYS)
    {
        // The nearest texel, because depths must not be mixed: the output may have another size.
        uint2 size;
        g_SceneDepth.GetDimensions(size.x, size.y);
        const uint2 texel = min(uint2(position * (float2(size) / g_Constants.outputExtent)), size - 1);
        if (depth * (1.0 + g_Constants.depthBias) < g_SceneDepth.Load(int3(texel, 0)))
        {
            color.a *= depthMode == DEPTH_MODE_TESTED ? 0.0 : g_Constants.occludedOpacity;
        }
    }
    return float4(g_Constants.isOutputSrgb != 0 ? color.rgb : LinearToSrgb(saturate(color.rgb)), color.a);
}

#endif // REALITY_GIZMOS_GIZMO_HLSLI
