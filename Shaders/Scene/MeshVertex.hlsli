// What the pixel shaders of the meshes receive, and how a vertex becomes it. Everything that draws meshes uses these
// functions, whatever comes before the rasterizer: see renderer::IndirectMeshPass.
#ifndef REALITY_SCENE_MESH_VERTEX_HLSLI
#define REALITY_SCENE_MESH_VERTEX_HLSLI

#include "Common/Octahedral.hlsli"
#include "Scene/SceneBindings.hlsli"

struct MeshVaryings
{
    // All the passes must get exactly the same depth, although their pipelines are different. precise forbids changing
    // the operations, but DXC does not decorate it as Invariant (18), which MoltenVK turns into [[invariant]] for Metal.
    [[vk::ext_decorate(18)]] precise float4 position : SV_Position;
    float3 normal : NORMAL;
    float4 tangent : TANGENT; // w: the sign of the bitangent.
    float4 texCoords : TEXCOORD0; // Both sets.
    float4 color : COLOR0;
    nointerpolation uint material : MATERIAL; // Its address in g_Materials / MATERIAL_BLOCK_ALIGNMENT.
    float3 previousClip : PREVIOUS_CLIP; // x, y and w of the clip position in the previous frame.
    nointerpolation uint2 identity : IDENTITY; // For Outline/Identity: the instance plus 1, and its outlineColor.
};

// Strides of docs/formats/rmesh.md.
static const uint POSITION_STRIDE = 12;
static const uint ATTRIBUTES_STRIDE = 16;
static const uint TEX_COORD_STRIDE = 8;
static const uint COLOR_STRIDE = 4;

// Zero stays zero, such as a direction along which the scale is zero: no NaN.
float3 SafeNormalize(float3 v)
{
    return v * rsqrt(max(dot(v, v), 1e-30));
}

// Two signed 16-bit integers.
int2 UnpackShorts(uint packed)
{
    return int2(int(packed << 16) >> 16, int(packed) >> 16);
}

// The encodings of core::MeshVertexAttributes.
float3 DecodeVertexNormal(uint packed)
{
    return DecodeOctahedral(max(UnpackShorts(packed) / 32767.0, -1.0));
}

// w: the handedness.
float4 DecodeVertexTangent(uint packed)
{
    const int2 value = UnpackShorts(packed);
    const float2 e = float2(max(value.x / 32767.0, -1.0), (abs(value.y) - 1) / 32766.0 * 2.0 - 1.0);
    return float4(DecodeOctahedral(e), value.y < 0 ? -1.0 : 1.0);
}

float3 TransformDirection(float4 rows[3], float3 direction)
{
    return float3(dot(rows[0].xyz, direction), dot(rows[1].xyz, direction), dot(rows[2].xyz, direction));
}

// vertex, here and below: of the LOD, whose vertices are in its bindless buffer.
float3 LoadVertexPosition(GpuLodData lod, uint vertex)
{
    return asfloat(BINDLESS_BUFFER(lod.vertexBuffer).Load3(vertex * POSITION_STRIDE));
}

// 0 without them.
float2 LoadVertexTexCoords1(GpuLodData lod, uint vertex)
{
    if (lod.texCoords1Offset == LOD_NO_STREAM)
    {
        return 0.0;
    }
    return asfloat(BINDLESS_BUFFER(lod.vertexBuffer).Load2(lod.texCoords1Offset + vertex * TEX_COORD_STRIDE));
}

// Both sets. The first one is after the normal and the tangent.
float4 LoadVertexTexCoords(GpuLodData lod, uint vertex)
{
    const uint address = lod.attributesOffset + vertex * ATTRIBUTES_STRIDE + 8;
    return float4(asfloat(BINDLESS_BUFFER(lod.vertexBuffer).Load2(address)), LoadVertexTexCoords1(lod, vertex));
}

// 1 without them.
float4 LoadVertexColor(GpuLodData lod, uint vertex)
{
    if (lod.colorsOffset == LOD_NO_STREAM)
    {
        return 1.0;
    }
    const uint color = BINDLESS_BUFFER(lod.vertexBuffer).Load(lod.colorsOffset + vertex * COLOR_STRIDE);
    return float4(color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF, color >> 24) / 255.0;
}

MeshVaryings LoadMeshVertex(uint instanceIndex, uint lodIndex, uint material, uint vertex)
{
    const GpuInstanceData instance = g_Instances[instanceIndex];
    const float3 translation = g_Translations[instanceIndex].xyz;
    const GpuLodData lod = g_Lods[lodIndex];

    MeshVaryings output;
    const float4 local = float4(LoadVertexPosition(lod, vertex), 1.0);
    precise const float4 relative = float4(dot(float4(instance.localToWorld[0].xyz, translation.x), local),
                                           dot(float4(instance.localToWorld[1].xyz, translation.y), local),
                                           dot(float4(instance.localToWorld[2].xyz, translation.z), local), 1.0);
    output.position = mul(g_View.viewProjection, relative);

    const GpuPreviousTransform previous = g_PreviousTransforms[instanceIndex];
    const float4 before = float4(dot(float4(previous.rows[0].xyz, translation.x + previous.rows[0].w), local),
                                 dot(float4(previous.rows[1].xyz, translation.y + previous.rows[1].w), local),
                                 dot(float4(previous.rows[2].xyz, translation.z + previous.rows[2].w), local), 1.0);
    output.previousClip = mul(g_View.previousViewProjection, before).xyw;

    const uint4 attributes =
        BINDLESS_BUFFER(lod.vertexBuffer).Load4(lod.attributesOffset + vertex * ATTRIBUTES_STRIDE);
    const float4 tangent = DecodeVertexTangent(attributes.y);
    output.normal = SafeNormalize(
        TransformDirection(instance.normalToWorld, DecodeVertexNormal(attributes.x)) * instance.orientation);
    output.tangent = float4(SafeNormalize(TransformDirection(instance.localToWorld, tangent.xyz)),
                            tangent.w * instance.orientation);

    output.texCoords = float4(asfloat(attributes.zw), LoadVertexTexCoords1(lod, vertex));
    output.color = LoadVertexColor(lod, vertex);
    output.material = material;
    output.identity = uint2(instanceIndex + 1, instance.outlineColor);
    return output;
}

#endif // REALITY_SCENE_MESH_VERTEX_HLSLI
