#ifndef REALITY_COMMON_FULLSCREEN_HLSLI
#define REALITY_COMMON_FULLSCREEN_HLSLI

struct FullscreenVaryings
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0; // (0, 0) is the top left corner of the image.
};

// A triangle that covers the image: draw 3 vertices without buffers nor culling. One triangle and not two, so that no
// pixel of the diagonal is shaded twice.
FullscreenVaryings MakeFullscreenVertex(uint vertex, float depth)
{
    FullscreenVaryings output;
    output.uv = float2((vertex << 1) & 2, vertex & 2);
    // NVRHI flips the viewport of Vulkan: +Y is up, as in Direct3D.
    output.position = float4(output.uv.x * 2.0 - 1.0, 1.0 - output.uv.y * 2.0, depth, 1.0);
    return output;
}

#endif // REALITY_COMMON_FULLSCREEN_HLSLI
