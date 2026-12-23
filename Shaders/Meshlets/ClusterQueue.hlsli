// What the passes of renderer::ClusterCulling and the draws of the clusters give to each other.
#ifndef REALITY_MESHLETS_CLUSTER_QUEUE_HLSLI
#define REALITY_MESHLETS_CLUSTER_QUEUE_HLSLI

// ShaderTypes/ClusterWorkItem.h: the build fails if their layouts differ.
struct ClusterWorkItem
{
    uint instance;
    uint element;
};

// ShaderTypes/ClusterBucketCount.h, where it is explained.
struct ClusterBucketCount
{
    uint clusters;
    uint triangles;
};

static const uint CLUSTER_BUCKET_COUNT = 8; // MeshPipelineVariant::kCount.
static const uint CLUSTER_BUCKET_TWO_SIDED = 2; // The bit of MeshPipelineVariant::ToIndex.
static const uint CLUSTER_GROUPS_X = 32768; // ClusterDrawLists::kGroupsX.

// ClusterBackend::IndexBuffer: an index is the place of the cluster in the list and the vertex in it.
static const uint CLUSTER_INDEX_VERTEX_BITS = 6;

// ShaderTypes/ClusterCullingLimits.h, where each field is explained.
struct ClusterCullingLimits
{
    uint instanceCount;
    uint meshCount;
    uint nodeCount;
    uint groupCount;
    uint clusterCount;
    uint drawCount;
    uint inputCapacity;
    uint nodeCapacity;
    uint candidateCapacity;
    uint visibleCapacity;
    uint deferredCapacity;
    uint triangleCapacity;
    uint options;
};

// The constants of ClusterCullingLimits.
static const uint CLUSTER_OPTION_CONE = 1u << 0;
static const uint CLUSTER_OPTION_RETEST = 1u << 1;
static const uint CLUSTER_OPTION_MESH_SHADER = 1u << 2;

#endif // REALITY_MESHLETS_CLUSTER_QUEUE_HLSLI
