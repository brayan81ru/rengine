#ifndef REALITY_SCENE_INSTANCE_HLSLI
#define REALITY_SCENE_INSTANCE_HLSLI

// ShaderTypes/InstanceData.h, where each field is explained: the build fails if their layouts differ.
struct InstanceData
{
    float4 localToRelative[3]; // Rows.
    float4 normalToRelative[3]; // Rows of the cofactors.
    uint vertexBuffer;
    uint attributesOffset;
    uint texCoords1Offset;
    uint colorsOffset;
    float orientation;
    uint reserved0;
    uint reserved1;
    uint reserved2;
};

static const uint INSTANCE_NO_STREAM = 0xFFFFFFFF; // InstanceData::kNoStream.

#endif // REALITY_SCENE_INSTANCE_HLSLI
