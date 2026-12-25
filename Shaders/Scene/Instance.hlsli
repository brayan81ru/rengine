#ifndef REALITY_SCENE_INSTANCE_HLSLI
#define REALITY_SCENE_INSTANCE_HLSLI

// ShaderTypes/GpuInstanceData.h, where each field is explained: the build fails if their layouts differ.
struct GpuInstanceData
{
    float4 localToWorld[3]; // Rows of the 3x3 matrix. The translation is apart, relative to the camera.
    float4 normalToWorld[3]; // Rows of the cofactors.
    float3 boundsCenter;
    float orientation;
    float3 boundsExtents;
    float maxScale;
    uint mesh;
    uint firstDraw;
    uint flags;
    uint outlineColor;
};

// ShaderTypes/GpuPreviousTransform.h.
struct GpuPreviousTransform
{
    float4 rows[3];
};

// The constants of GpuInstanceData.
static const uint INSTANCE_FLAG_ACTIVE = 1u << 0;
static const uint INSTANCE_FLAG_SELECTED = 1u << 1;
static const uint INSTANCE_FLAG_CLUSTERS = 1u << 2;

// ShaderTypes/InstanceDrawData.h.
struct InstanceDrawData
{
    uint material;
    uint batch;
    uint bucket;
    uint firstIndex;
};

static const uint INSTANCE_DRAW_NOT_OPAQUE = 0xFFFFFFFF; // InstanceDrawData::kNotOpaque.

#endif // REALITY_SCENE_INSTANCE_HLSLI
