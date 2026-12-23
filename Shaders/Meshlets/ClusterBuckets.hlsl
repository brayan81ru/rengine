// The third step of renderer::ClusterCulling: orders the visible clusters by pipeline, with a counting sort, and writes
// the arguments of the draws.
#include "Culling/WorkQueue.hlsli"
#include "Meshlets/ClusterQueue.hlsli"
#include "Scene/SceneBindings.hlsli"

[[vk::push_constant]] ClusterCullingLimits g_Limits;

[[vk::binding(16, SCENE_PASS_SET)]] StructuredBuffer<ClusterWorkItem> g_Visible;
[[vk::binding(17, SCENE_PASS_SET)]] StructuredBuffer<WorkQueueHeader> g_VisibleHeader;
// Of ClusterCulling.hlsl. BucketCS leaves, instead, the first place of each bucket: the next one that is free.
[[vk::binding(18, SCENE_PASS_SET)]] RWStructuredBuffer<ClusterBucketCount> g_BucketCounts;
[[vk::binding(19, SCENE_PASS_SET)]] RWStructuredBuffer<uint2> g_Buckets; // The first cluster and how many.
[[vk::binding(20, SCENE_PASS_SET)]] RWStructuredBuffer<uint> g_Arguments; // Of ClusterDrawLists::arguments.
[[vk::binding(21, SCENE_PASS_SET)]] RWStructuredBuffer<ClusterWorkItem> g_SortedClusters;

[numthreads(1, 1, 1)]
void BucketCS()
{
    uint firstCluster = 0;
    uint firstTriangle = 0;
    for (uint bucket = 0; bucket < CLUSTER_BUCKET_COUNT; ++bucket)
    {
        const ClusterBucketCount count = g_BucketCounts[bucket];
        g_Buckets[bucket] = uint2(firstCluster, count.clusters);
        if ((g_Limits.options & CLUSTER_OPTION_MESH_SHADER) != 0)
        {
            // nvrhi::DispatchIndirectArguments.
            const uint first = bucket * 3;
            g_Arguments[first + 0] = min(count.clusters, CLUSTER_GROUPS_X);
            g_Arguments[first + 1] = (count.clusters + CLUSTER_GROUPS_X - 1) / CLUSTER_GROUPS_X;
            g_Arguments[first + 2] = 1;
        }
        else
        {
            // nvrhi::DrawIndexedIndirectArguments. What does not fit is dropped by ClusterTriangles.hlsl.
            const uint triangles = min(count.triangles, g_Limits.triangleCapacity - firstTriangle);
            const uint first = bucket * 5;
            g_Arguments[first + 0] = triangles * 3;
            g_Arguments[first + 1] = 1;
            g_Arguments[first + 2] = firstTriangle * 3;
            g_Arguments[first + 3] = 0;
            g_Arguments[first + 4] = 0;
            g_BucketCounts[bucket].triangles = firstTriangle;
            firstTriangle += triangles;
        }
        g_BucketCounts[bucket].clusters = firstCluster;
        firstCluster += count.clusters;
    }
}

[numthreads(WORK_QUEUE_GROUP_SIZE, 1, 1)]
void ScatterCS(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= min(g_VisibleHeader[0].itemCount, g_Limits.visibleCapacity))
    {
        return;
    }
    const ClusterWorkItem item = g_Visible[id.x]; // ClusterCulling.hlsl has checked all its indices.
    const uint bucket =
        g_InstanceDraws[g_Instances[item.instance].firstDraw + g_Clusters[item.element].submesh].bucket;
    uint place;
    InterlockedAdd(g_BucketCounts[bucket].clusters, 1u, place);
    g_SortedClusters[place] = item;
}
