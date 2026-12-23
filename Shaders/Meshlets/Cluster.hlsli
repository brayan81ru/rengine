// The tables of the hierarchies of clusters: renderer::MeshTables and docs/formats/rmesh.md.
#ifndef REALITY_MESHLETS_CLUSTER_HLSLI
#define REALITY_MESHLETS_CLUSTER_HLSLI

// ShaderTypes/GpuCluster.h, where each field is explained: the build fails if their layouts differ.
struct GpuCluster
{
    float3 boundsCenter;
    float boundsRadius;
    float3 lodCenter;
    float lodRadius;
    float lodError;
    uint cone;
    uint verticesOffset;
    uint trianglesOffset;
    uint counts;
    uint submesh;
    uint level;
    uint reserved0;
};

// ShaderTypes/GpuClusterGroup.h.
struct GpuClusterGroup
{
    float3 center;
    float radius;
    float parentError;
    uint firstCluster;
    uint clusterCount;
    uint reserved0;
};

// ShaderTypes/GpuClusterNode.h.
struct GpuClusterNode
{
    float3 center;
    float radius;
    float maxParentError;
    uint firstChild;
    uint childCount;
    uint isLeaf;
};

// Limits of core::MeshClusterFormat.
static const uint CLUSTER_MAX_VERTICES = 64;
static const uint CLUSTER_MAX_TRIANGLES = 124;
static const uint CLUSTER_MAX_GROUP_CLUSTERS = 32;
static const uint CLUSTER_MAX_NODE_CHILDREN = 8;

uint GetClusterVertexCount(GpuCluster cluster)
{
    return min(cluster.counts & 0xFF, CLUSTER_MAX_VERTICES);
}

uint GetClusterTriangleCount(GpuCluster cluster)
{
    return min((cluster.counts >> 8) & 0xFF, CLUSTER_MAX_TRIANGLES); // GpuCluster::kTriangleCountShift.
}

// Three vertices of a cluster.
uint3 UnpackClusterTriangle(uint packed)
{
    return uint3(packed, packed >> 8, packed >> 16) & 0xFF;
}

#endif // REALITY_MESHLETS_CLUSTER_HLSLI
