// The geometry passes, see renderer::GeometryPasses: mainVS alone or with maskedPS for the depth, and mainVS with
// gbufferPS for the G-buffer.
#include "Common/Octahedral.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "Scene/MeshBindings.hlsli"

struct Varyings
{
    // Both passes must get exactly the same depth, although their pipelines are different. precise forbids changing the
    // operations, but DXC does not decorate it as Invariant (18), which MoltenVK turns into [[invariant]] for Metal.
    [[vk::ext_decorate(18)]] precise float4 position : SV_Position;
    float3 normal : NORMAL;
    float4 tangent : TANGENT; // w: the sign of the bitangent.
    float4 texCoords : TEXCOORD0; // Both sets.
    float4 color : COLOR0;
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

Varyings mainVS(uint vertex : SV_VertexID)
{
    const InstanceData instance = g_Instances[g_Draw.instanceIndex];
    const ByteAddressBuffer vertices = g_BindlessBuffers[instance.vertexBuffer];

    Varyings output;
    const float4 local = float4(asfloat(vertices.Load3(vertex * POSITION_STRIDE)), 1.0);
    precise const float4 relative = float4(dot(instance.localToRelative[0], local), dot(instance.localToRelative[1], local),
                                           dot(instance.localToRelative[2], local), 1.0);
    output.position = mul(g_View.viewProjection, relative);

    const uint4 attributes = vertices.Load4(instance.attributesOffset + vertex * ATTRIBUTES_STRIDE);
    const float4 tangent = DecodeVertexTangent(attributes.y);
    output.normal = SafeNormalize(
        TransformDirection(instance.normalToRelative, DecodeVertexNormal(attributes.x)) * instance.orientation);
    output.tangent = float4(SafeNormalize(TransformDirection(instance.localToRelative, tangent.xyz)),
                            tangent.w * instance.orientation);

    output.texCoords = float4(asfloat(attributes.zw), 0.0, 0.0);
    if (instance.texCoords1Offset != INSTANCE_NO_STREAM)
    {
        output.texCoords.zw = asfloat(vertices.Load2(instance.texCoords1Offset + vertex * TEX_COORD_STRIDE));
    }
    output.color = 1.0;
    if (instance.colorsOffset != INSTANCE_NO_STREAM)
    {
        const uint color = vertices.Load(instance.colorsOffset + vertex * COLOR_STRIDE);
        output.color = float4(color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF, color >> 24) / 255.0;
    }
    return output;
}

// Linear, with alpha.
float4 GetBaseColor(MaterialData material, Varyings input)
{
    return material.baseColorFactor * input.color *
           SampleMaterial(material, MATERIAL_SLOT_BASE_COLOR, material.baseColorTexture, input.texCoords, 1.0);
}

// Only for masked materials. The test of depth of the G-buffer pass rejects what is discarded here.
void maskedPS(Varyings input)
{
    const MaterialData material = g_Materials[g_Draw.materialIndex];
    if (GetBaseColor(material, input).a < material.alphaCutoff)
    {
        discard;
    }
}

// The normal of shading of the front face.
// Source: Mikkelsen, "Simulation of Wrinkled Surfaces Revisited", 2008, and http://www.mikktspace.com: the bitangent
// is computed per pixel, and the interpolated vectors are not normalized.
float3 GetNormal(MaterialData material, Varyings input)
{
    if (material.normalTexture == BINDLESS_INVALID_INDEX)
    {
        return SafeNormalize(input.normal);
    }
    // Only X and Y are stored. As in glTF, the scale does not change Z.
    const float2 xy =
        SampleMaterial(material, MATERIAL_SLOT_NORMAL, material.normalTexture, input.texCoords, 0.5).xy * 2.0 - 1.0;
    const float z = sqrt(saturate(1.0 - dot(xy, xy)));
    const float3 bitangent = cross(input.normal, input.tangent.xyz) * input.tangent.w;
    return SafeNormalize((input.tangent.xyz * xy.x + bitangent * xy.y) * material.normalScale + input.normal * z);
}

GBufferTargets gbufferPS(Varyings input, bool isFrontFace : SV_IsFrontFace)
{
    const MaterialData material = g_Materials[g_Draw.materialIndex];
    const float4 metallicRoughness =
        SampleMaterial(material, MATERIAL_SLOT_METALLIC_ROUGHNESS, material.metallicRoughnessTexture, input.texCoords, 1.0);
    const float occlusion =
        SampleMaterial(material, MATERIAL_SLOT_OCCLUSION, material.occlusionTexture, input.texCoords, 1.0).r;
    const float3 emissive =
        SampleMaterial(material, MATERIAL_SLOT_EMISSIVE, material.emissiveTexture, input.texCoords, 1.0).rgb;

    Surface surface;
    surface.baseColor = GetBaseColor(material, input).rgb;
    surface.occlusion = lerp(1.0, occlusion, material.occlusionStrength);
    surface.roughness = material.roughnessFactor * metallicRoughness.g;
    surface.metallic = material.metallicFactor * metallicRoughness.b;
    surface.reflectance = material.reflectance;
    // The whole normal, after the normal map, as in glTF: a bump seen from behind is a dent.
    surface.normal = GetNormal(material, input);
    if ((material.flags & MATERIAL_FLAG_TWO_SIDED) != 0 && !isFrontFace)
    {
        surface.normal = -surface.normal;
    }
    return EncodeGBuffer(surface, material.emissiveFactor * emissive * g_View.exposure);
}
