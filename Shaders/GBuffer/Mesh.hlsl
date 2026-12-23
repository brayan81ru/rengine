// The meshes in every raster pass, see renderer::IndirectMeshPass and renderer::DeferredGeometry. The vertices come from
// mainVS for the LODs and, for the clusters, from clusterVS or clusterMS; they go alone or with maskedPS for the depth,
// and with gbufferPS for the G-buffer.
#include "GBuffer/GBuffer.hlsli"
#include "Meshlets/ClusterQueue.hlsli"
#include "Scene/Draw.hlsli"
#include "Scene/MeshVertex.hlsli"

[[vk::binding(16, SCENE_PASS_SET)]] StructuredBuffer<VisibleDraw> g_VisibleDraws;
[[vk::binding(17, SCENE_PASS_SET)]] StructuredBuffer<ClusterWorkItem> g_VisibleClusters; // Ordered by bucket.
[[vk::binding(18, SCENE_PASS_SET)]] StructuredBuffer<uint2> g_Buckets; // The first cluster of each one and how many.
[[vk::push_constant]] DrawListConstants g_DrawList;

// instance: in SPIR-V, SV_InstanceID includes the first instance of the command, so it is a place in the whole list.
MeshVaryings mainVS(uint vertex : SV_VertexID, uint instance : SV_InstanceID)
{
    const VisibleDraw draw = g_VisibleDraws[instance];
    return LoadMeshVertex(draw.instance, draw.lod, draw.material, vertex);
}

// A vertex of a cluster, which is one of those of LOD 0. Both backends use it, so the image is the same.
MeshVaryings LoadClusterVertex(ClusterWorkItem item, GpuCluster cluster, uint vertex)
{
    const GpuInstanceData instance = g_Instances[item.instance];
    const GpuMeshData mesh = g_Meshes[instance.mesh];
    const uint material = g_InstanceDraws[instance.firstDraw + cluster.submesh].material;
    const uint index = BINDLESS_BUFFER(mesh.clusterBuffer).Load(cluster.verticesOffset + vertex * 4);
    return LoadMeshVertex(item.instance, mesh.firstLod, material, index);
}

// renderer::ClusterBackend::IndexBuffer. The index is not the one of a vertex: see ClusterTriangles.hlsl.
MeshVaryings clusterVS(uint index : SV_VertexID)
{
    const ClusterWorkItem item = g_VisibleClusters[index >> CLUSTER_INDEX_VERTEX_BITS];
    return LoadClusterVertex(item, g_Clusters[item.element], index & (CLUSTER_MAX_VERTICES - 1));
}

// renderer::ClusterBackend::MeshShader. One group for each cluster of the bucket, in rows of CLUSTER_GROUPS_X.
[outputtopology("triangle")]
[numthreads(CLUSTER_MAX_VERTICES, 1, 1)]
void clusterMS(uint3 group : SV_GroupID, uint thread : SV_GroupIndex,
               out vertices MeshVaryings vertices[CLUSTER_MAX_VERTICES],
               out indices uint3 triangles[CLUSTER_MAX_TRIANGLES])
{
    const uint2 bucket = g_Buckets[g_DrawList.bucket];
    const uint place = group.y * CLUSTER_GROUPS_X + group.x;
    if (place >= bucket.y)
    {
        SetMeshOutputCounts(0, 0); // What is left of the last row.
        return;
    }
    const ClusterWorkItem item = g_VisibleClusters[bucket.x + place];
    const GpuCluster cluster = g_Clusters[item.element];
    const uint vertexCount = GetClusterVertexCount(cluster);
    const uint triangleCount = GetClusterTriangleCount(cluster);
    SetMeshOutputCounts(vertexCount, triangleCount);
    if (thread < vertexCount)
    {
        vertices[thread] = LoadClusterVertex(item, cluster, thread);
    }
    const uint buffer = g_Meshes[g_Instances[item.instance].mesh].clusterBuffer;
    for (uint i = thread; i < triangleCount; i += CLUSTER_MAX_VERTICES)
    {
        triangles[i] = UnpackClusterTriangle(BINDLESS_BUFFER(buffer).Load(cluster.trianglesOffset + i * 4));
    }
}

// Linear, with alpha.
float4 GetBaseColor(MaterialData material, MeshVaryings input)
{
    return material.baseColorFactor * input.color *
           SampleMaterial(material, MATERIAL_SLOT_BASE_COLOR, material.baseColorTexture, input.texCoords, 1.0);
}

// Only for masked materials. The test of depth of the G-buffer pass rejects what is discarded here.
void maskedPS(MeshVaryings input)
{
    const MaterialData material = g_Materials[input.material];
    if (GetBaseColor(material, input).a < material.alphaCutoff)
    {
        discard;
    }
}

// The normal of shading of the front face.
// Source: Mikkelsen, "Simulation of Wrinkled Surfaces Revisited", 2008, and http://www.mikktspace.com: the bitangent
// is computed per pixel, and the interpolated vectors are not normalized.
float3 GetNormal(MaterialData material, MeshVaryings input)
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

GBufferTargets gbufferPS(MeshVaryings input, bool isFrontFace : SV_IsFrontFace)
{
    const MaterialData material = g_Materials[input.material];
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
