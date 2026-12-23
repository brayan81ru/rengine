// What a material can read of the pixel of a mesh. See docs/architecture/materials.md.
#ifndef REALITY_MATERIAL_MATERIAL_INPUT_HLSLI
#define REALITY_MATERIAL_MATERIAL_INPUT_HLSLI

#include "Scene/MeshVertex.hlsli"

struct MaterialInput
{
    float4 texCoords; // Both sets, for SampleMaterialTexture.
    float4 color; // Of the vertices, linear. 1 without them.
    float3 normal; // Of the vertices, interpolated: world space, not normalized, of the front face.
    float4 tangent; // As normal. w: the sign of the bitangent.
    float3 position; // World space, relative to the camera, in meters.
    float3 view; // World space, normalized, towards the camera.
    float3 fragment; // The pixel in xy, as SV_Position, and its depth in z.
    bool isFrontFace;
};

MaterialInput MakeMaterialInput(MeshVaryings varyings, bool isFrontFace)
{
    const float4 ray = GetPixelRay(g_View, varyings.position.xy);
    MaterialInput input;
    input.texCoords = varyings.texCoords;
    input.color = varyings.color;
    input.normal = varyings.normal;
    input.tangent = varyings.tangent;
    input.position = GetPositionOnRay(ray, varyings.position.z);
    input.view = -normalize(ray.xyz);
    input.fragment = varyings.position.xyz;
    input.isFrontFace = isFrontFace;
    return input;
}

// The normal of the triangle, in world space and normalized, on the side of the camera. Only in pixel shaders.
float3 GetGeometricNormal(MaterialInput input)
{
    const float3 normal = normalize(cross(ddy(input.position), ddx(input.position)));
    return dot(normal, input.view) < 0.0 ? -normal : normal;
}

// The normal of shading, in world space and normalized. It is flipped in the back faces of a two-sided material: the
// whole normal, after the normal map, as in glTF, so a bump seen from behind is a dent.
// normal: in tangent space, with +Y up. (0, 0, 1) is the one of the vertices.
//
// Source: Mikkelsen, "Simulation of Wrinkled Surfaces Revisited", 2008, and http://www.mikktspace.com: the bitangent
// is computed per pixel, and the interpolated vectors are not normalized.
float3 GetWorldNormal(MaterialInput input, MaterialBlockHeader header, float3 normal)
{
    const float3 bitangent = cross(input.normal, input.tangent.xyz) * input.tangent.w;
    const float3 world =
        SafeNormalize(input.tangent.xyz * normal.x + bitangent * normal.y + input.normal * normal.z);
    return (header.flags & MATERIAL_FLAG_TWO_SIDED) != 0 && !input.isFrontFace ? -world : world;
}

#endif // REALITY_MATERIAL_MATERIAL_INPUT_HLSLI
