// The lines of renderer::GizmoPass: segments with round ends and a constant thickness in pixels.
#include "Gizmos/Gizmo.hlsli"

// ShaderTypes/GizmoLineData.h, where each field is explained: the build fails if their layouts differ.
struct GizmoLineData
{
    float3 start;
    float thickness;
    float3 end;
    uint depthMode;
    float4 color;
};
[[vk::binding(1, 0)]] StructuredBuffer<GizmoLineData> g_Lines;

struct Varyings
{
    float4 position : SV_Position;
    nointerpolation float4 ends : ENDS; // In pixels: the start in xy and the end in zw.
    nointerpolation float2 depths : DEPTHS; // Of the ends.
    nointerpolation float4 color : COLOR0;
    nointerpolation float radius : RADIUS; // Pixels.
    nointerpolation uint depthMode : DEPTHMODE;
};

// Leaves the part of the segment whose distance to a plane, linear between startDistance and endDistance, is not
// negative. false if there is none. Weighting both ends, instead of start + (end - start) * t, keeps the precision when
// the end that is cut is very far away.
bool ClipToPlane(inout float4 start, inout float4 end, float startDistance, float endDistance)
{
    if (startDistance < 0.0 && endDistance < 0.0)
    {
        return false;
    }
    if (startDistance < 0.0)
    {
        start = (start * endDistance - end * startDistance) / (endDistance - startDistance);
    }
    else if (endDistance < 0.0)
    {
        end = (end * startDistance - start * endDistance) / (startDistance - endDistance);
    }
    return true;
}

// In clip space. guard: how far from the center of the screen the sides are, 1 is its edge. The near plane is needed to
// project. The sides keep the coordinates small: otherwise the pixel shader would lose its precision with an end next
// to the camera, which goes to millions of pixels.
// Source: Blinn and Newell, "Clipping Using Homogeneous Coordinates", SIGGRAPH 1978.
bool ClipToView(inout float4 start, inout float4 end, float2 guard)
{
    return ClipToPlane(start, end, start.w - start.z, end.w - end.z) &&
           ClipToPlane(start, end, guard.x * start.w - start.x, guard.x * end.w - end.x) &&
           ClipToPlane(start, end, guard.x * start.w + start.x, guard.x * end.w + end.x) &&
           ClipToPlane(start, end, guard.y * start.w - start.y, guard.y * end.w - end.y) &&
           ClipToPlane(start, end, guard.y * start.w + start.y, guard.y * end.w + end.y);
}

// From clip space to pixels. NVRHI flips the viewport of Vulkan: +Y is up in clip space.
float2 ToPixels(float4 clip)
{
    return (float2(clip.x, -clip.y) / clip.w * 0.5 + 0.5) * g_Constants.outputExtent;
}

Varyings mainVS(uint vertex : SV_VertexID)
{
    const GizmoLineData segment = g_Lines[vertex / 6];
    // Two triangles of the corners 0 1 2 and 1 2 3. Bit 0: at the end. Bit 1: the side.
    const uint index = vertex % 6;
    const uint corner = index < 3 ? index : index - 2;

    Varyings output;
    output.radius = max(segment.thickness, 1.0) * 0.5;
    output.color = segment.color;
    output.color.a *= min(segment.thickness, 1.0); // Under a pixel it fades, instead of having gaps.
    output.depthMode = segment.depthMode;
    output.position = float4(0.0, 0.0, 0.0, 1.0);
    output.ends = 0.0;
    output.depths = 0.0;

    // With a margin of one pixel for the antialiasing, and the ends that are cut at the sides out of the screen.
    const float margin = output.radius + 1.0;
    const float2 guard = 1.0 + 4.0 * margin / g_Constants.outputExtent;
    float4 start = mul(g_View.viewProjection, float4(segment.start, 1.0));
    float4 end = mul(g_View.viewProjection, float4(segment.end, 1.0));
    if (!ClipToView(start, end, guard))
    {
        return output; // The same position in all the vertices: nothing is drawn.
    }

    const float2 startPixel = ToPixels(start);
    const float2 endPixel = ToPixels(end);
    const float2 offset = endPixel - startPixel;
    const float distance = length(offset);
    const float2 direction = distance > 1.0e-4 ? offset / distance : float2(1.0, 0.0);
    const float2 side = float2(-direction.y, direction.x);
    const float2 pixel = ((corner & 1) != 0 ? endPixel + direction * margin : startPixel - direction * margin) +
                         side * ((corner & 2) != 0 ? margin : -margin);
    const float2 ndc = pixel / g_Constants.outputExtent * 2.0 - 1.0;
    output.position = float4(ndc.x, -ndc.y, 0.0, 1.0);
    output.ends = float4(startPixel, endPixel);
    output.depths = float2(start.z / start.w, end.z / end.w);
    return output;
}

float4 mainPS(Varyings input) : SV_Target0
{
    const float2 start = input.ends.xy;
    const float2 offset = input.ends.zw - start;
    const float2 position = input.position.xy;
    const float t = saturate(dot(position - start, offset) / max(dot(offset, offset), 1.0e-8));
    const float distance = length(position - (start + offset * t));

    float4 color = input.color;
    color.a *= saturate(input.radius + 0.5 - distance);
    // The depth, near / distance, is linear on the screen.
    return ShadeGizmo(color, input.depthMode, position, lerp(input.depths.x, input.depths.y, t));
}
