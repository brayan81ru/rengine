// The last step of renderer::ClusterCulling with ClusterBackend::IndexBuffer: the triangles of the visible clusters, in
// one index buffer.
//
// Source: Wihlidal, "Optimizing the Graphics Pipeline with Compute", GDC 2016.
#include "Culling/Counters.hlsli"
#include "Culling/WorkQueue.hlsli"
#include "Meshlets/ClusterQueue.hlsli"
#include "Scene/SceneBindings.hlsli"

[[vk::push_constant]] ClusterCullingLimits g_Limits;

[[vk::binding(16, SCENE_PASS_SET)]] StructuredBuffer<ClusterWorkItem> g_VisibleClusters; // Ordered by bucket.
[[vk::binding(17, SCENE_PASS_SET)]] StructuredBuffer<WorkQueueHeader> g_VisibleHeader;
[[vk::binding(18, SCENE_PASS_SET)]] StructuredBuffer<uint> g_Arguments; // nvrhi::DrawIndexedIndirectArguments.
[[vk::binding(19, SCENE_PASS_SET)]] RWStructuredBuffer<ClusterBucketCount> g_NextPlaces; // Of BucketCS.
[[vk::binding(20, SCENE_PASS_SET)]] RWStructuredBuffer<uint> g_Indices;
[[vk::binding(21, SCENE_PASS_SET)]] RWStructuredBuffer<CullingCounters> g_Counters;

[numthreads(WORK_QUEUE_GROUP_SIZE, 1, 1)]
void TriangleCS(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= min(g_VisibleHeader[0].itemCount, g_Limits.visibleCapacity))
    {
        return;
    }
    const ClusterWorkItem item = g_VisibleClusters[id.x];
    const GpuInstanceData instance = g_Instances[item.instance];
    const GpuCluster cluster = g_Clusters[item.element];
    const uint bucket = g_InstanceDraws[instance.firstDraw + cluster.submesh].bucket;
    const uint count = GetClusterTriangleCount(cluster);

    uint first;
    InterlockedAdd(g_NextPlaces[bucket].triangles, count, first);
    // Only the part that fits: the draw reads everything up to the end of its range, which must have been written.
    const uint end = (g_Arguments[bucket * 5 + 2] + g_Arguments[bucket * 5]) / 3;
    const uint fitting = min(count, end - min(first, end));
    if (fitting < count)
    {
        InterlockedAdd(g_Counters[0].droppedItems, 1u);
    }

    const uint buffer = g_Meshes[instance.mesh].clusterBuffer;
    const uint base = id.x << CLUSTER_INDEX_VERTEX_BITS;
    for (uint i = 0; i < fitting; ++i)
    {
        const uint3 vertices = UnpackClusterTriangle(BINDLESS_BUFFER(buffer).Load(cluster.trianglesOffset + i * 4));
        const uint place = (first + i) * 3;
        g_Indices[place + 0] = base | vertices.x;
        g_Indices[place + 1] = base | vertices.y;
        g_Indices[place + 2] = base | vertices.z;
    }
}
