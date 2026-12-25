// What a pass needs to trace rays through the scene and to read the material of a hit: the bindings of
// renderer::RayTracingView, and two functions. The loop of the query is of each pass. Only for compute shaders: see
// docs/architecture/raytracing.md.
#ifndef REALITY_RAY_TRACING_RAY_SCENE_HLSLI
#define REALITY_RAY_TRACING_RAY_SCENE_HLSLI

#include "Scene/MeshVertex.hlsli"

[[vk::binding(16, SCENE_PASS_SET)]] RaytracingAccelerationStructure g_SceneTlas;
[[vk::binding(17, SCENE_PASS_SET)]] StructuredBuffer<uint> g_Indices; // Of all the meshes. See InstanceDrawData.

// RayTracingView::kAllRays and kCasterRays.
static const uint RAY_MASK_ALL = 0xFF;
static const uint RAY_MASK_CASTERS = 0x02;

// ShaderTypes/MaterialRayColor.h.
static const uint MATERIAL_RAY_COLOR_OFFSET_BITS = 16;
static const uint MATERIAL_RAY_COLOR_MAX_OFFSET = (1u << MATERIAL_RAY_COLOR_OFFSET_BITS) - 1u;

static const float MAX_ANISOTROPY = 16.0; // Of renderer::MaterialSamplers.

// A triangle that a ray crosses, committed or not. See renderer::RayTracingScene for the meaning of each number.
struct RayHit
{
    uint instance;
    uint geometry;
    uint primitive;
    float2 barycentrics;
};

RayHit MakeRayHit(uint instance, uint geometry, uint primitive, float2 barycentrics)
{
    RayHit hit;
    hit.instance = instance;
    hit.geometry = geometry;
    hit.primitive = primitive;
    hit.barycentrics = barycentrics;
    return hit;
}

// Macros and not functions, because RayQuery is a different type for each combination of flags.
#define CANDIDATE_RAY_HIT(query)                                                                                      \
    MakeRayHit(query.CandidateInstanceID(), query.CandidateGeometryIndex(), query.CandidatePrimitiveIndex(),          \
               query.CandidateTriangleBarycentrics())
#define COMMITTED_RAY_HIT(query)                                                                                      \
    MakeRayHit(query.CommittedInstanceID(), query.CommittedGeometryIndex(), query.CommittedPrimitiveIndex(),          \
               query.CommittedTriangleBarycentrics())

struct RaySurface
{
    float3 baseColor; // Linear.
    float opacity; // For MaterialBlockHeader::alphaCutoff.
    float3 normal; // Of the triangle, world space, normalized, on the side from which the ray comes.
};

InstanceDrawData LoadRayDraw(RayHit hit)
{
    return g_InstanceDraws[g_Instances[hit.instance].firstDraw + hit.geometry]; // Those of LOD 0 are the first ones.
}

// header: of the material of draw. The rest, as LoadRaySurface.
RaySurface EvaluateRaySurface(RayHit hit, InstanceDrawData draw, MaterialBlockHeader header, float3 direction,
                              float coneWidth)
{
    const GpuInstanceData instance = g_Instances[hit.instance];
    const GpuLodData lod = g_Lods[g_Meshes[instance.mesh].firstLod];
    const uint firstIndex = draw.firstIndex + 3 * hit.primitive;
    const uint3 vertices = uint3(g_Indices[firstIndex], g_Indices[firstIndex + 1], g_Indices[firstIndex + 2]);
    const float3 weights =
        float3(1.0 - hit.barycentrics.x - hit.barycentrics.y, hit.barycentrics.x, hit.barycentrics.y);

    const float3 position = LoadVertexPosition(lod, vertices.x);
    const float3 edge1 = TransformDirection(instance.localToWorld, LoadVertexPosition(lod, vertices.y) - position);
    const float3 edge2 = TransformDirection(instance.localToWorld, LoadVertexPosition(lod, vertices.z) - position);
    const float3 scaledNormal = cross(edge1, edge2); // As long as twice the area of the triangle.
    const float3 normal = SafeNormalize(scaledNormal);
    const float cosine = dot(normal, direction);

    RaySurface surface;
    surface.normal = cosine > 0.0 ? -normal : normal;
    float4 color = 1.0;
    const uint factorOffset = header.rayColor & MATERIAL_RAY_COLOR_MAX_OFFSET;
    const uint textureOffset = header.rayColor >> MATERIAL_RAY_COLOR_OFFSET_BITS;
    const uint block = draw.material * MATERIAL_BLOCK_ALIGNMENT;
    if (header.rayColor != 0)
    {
        color = weights.x * LoadVertexColor(lod, vertices.x) + weights.y * LoadVertexColor(lod, vertices.y)
            + weights.z * LoadVertexColor(lod, vertices.z);
    }
    if (factorOffset != 0)
    {
        color *= asfloat(g_Materials.Load4(block + factorOffset));
    }
    if (textureOffset != 0)
    {
        const float4 texCoords0 = LoadVertexTexCoords(lod, vertices.x);
        const float4 texCoords1 = LoadVertexTexCoords(lod, vertices.y);
        const float4 texCoords2 = LoadVertexTexCoords(lod, vertices.z);
        const float4 texCoords = weights.x * texCoords0 + weights.y * texCoords1 + weights.z * texCoords2;
        // The cone on the surface is an ellipse. How much of each set of coordinates its short axis covers, or a sixteenth of
        // the long one if that is more: the mip that the anisotropic samplers of raster take. The formula of the source
        // takes the long axis, and then the blurred opacity makes the holes of grazed leaves larger than those of raster.
        //
        // Source: Akenine-Moller et al., "Texture Level of Detail Strategies for Real-Time Ray Tracing", Ray Tracing Gems,
        // 2019, equation 34. The size of the texture, which is also there, is in SampleMaterialTextureLevel.
        const float4 side1 = texCoords1 - texCoords0;
        const float4 side2 = texCoords2 - texCoords0;
        const float2 texCoordAreas =
            float2(abs(side1.x * side2.y - side1.y * side2.x), abs(side1.z * side2.w - side1.w * side2.z));
        const float2 scale = sqrt(texCoordAreas / max(length(scaledNormal), 1e-30));
        const float2 widths = scale * coneWidth * max(1.0, 1.0 / (MAX_ANISOTROPY * max(abs(cosine), 1e-4)));
        color *= SampleMaterialTextureLevel(MakeMaterialTexture(g_Materials.Load(block + textureOffset), 1.0), texCoords,
                                            widths);
    }
    surface.baseColor = color.rgb;
    surface.opacity = color.a;
    return surface;
}

// What the rays see of the material of a hit: see renderer::MaterialRayColor.
// direction: of the ray, normalized. coneWidth: of the cone of the ray at the hit, in meters. 0 is the largest mip.
RaySurface LoadRaySurface(RayHit hit, float3 direction, float coneWidth)
{
    const InstanceDrawData draw = LoadRayDraw(hit);
    return EvaluateRaySurface(hit, draw, LoadMaterialHeader(draw.material * MATERIAL_BLOCK_ALIGNMENT), direction,
                              coneWidth);
}

// Whether a candidate stops the ray: not if its submesh blends, nor in the holes of a masked material. Whoever does not
// want the back faces of the materials of one side rejects them before.
bool IsRayCandidateSolid(RayHit hit, float3 direction, float coneWidth)
{
    const InstanceDrawData draw = LoadRayDraw(hit);
    if (draw.batch == INSTANCE_DRAW_NOT_OPAQUE)
    {
        return false;
    }
    const MaterialBlockHeader header = LoadMaterialHeader(draw.material * MATERIAL_BLOCK_ALIGNMENT);
    return (header.flags & MATERIAL_FLAG_MASKED) == 0
        || EvaluateRaySurface(hit, draw, header, direction, coneWidth).opacity >= header.alphaCutoff;
}

#endif // REALITY_RAY_TRACING_RAY_SCENE_HLSLI
