// The first step of renderer::ClusterCulling: from the visible instances to the clusters of the groups whose replacement
// is not detailed enough. One dispatch for each level of the nodes.
//
// Source: Karis, Stubbe and Wihlidal, "A Deep Dive into Nanite Virtualized Geometry", SIGGRAPH 2021. There, a single
// dispatch whose threads wait for the work of others; here, one for each level, because not all the GPUs guarantee that
// those threads go on.
#include "Culling/Counters.hlsli"
#include "Culling/WorkQueue.hlsli"
#include "Meshlets/ClusterQueue.hlsli"
#include "Meshlets/ClusterTests.hlsli"
#include "Scene/SceneBindings.hlsli"

[[vk::push_constant]] ClusterCullingLimits g_Limits;

[[vk::binding(16, SCENE_PASS_SET)]] ConstantBuffer<CullingConstants> g_Culling;
[[vk::binding(17, SCENE_PASS_SET)]] StructuredBuffer<uint> g_InputInstances; // Of RootCS.
[[vk::binding(17, SCENE_PASS_SET)]] StructuredBuffer<ClusterWorkItem> g_InputNodes; // Of NodeCS.
[[vk::binding(18, SCENE_PASS_SET)]] StructuredBuffer<WorkQueueHeader> g_InputHeader;
[[vk::binding(19, SCENE_PASS_SET)]] RWStructuredBuffer<ClusterWorkItem> g_Nodes; // Of the next level.
[[vk::binding(20, SCENE_PASS_SET)]] RWStructuredBuffer<WorkQueueHeader> g_NodesHeader;
[[vk::binding(21, SCENE_PASS_SET)]] RWStructuredBuffer<ClusterWorkItem> g_Candidates; // Clusters.
[[vk::binding(22, SCENE_PASS_SET)]] RWStructuredBuffer<WorkQueueHeader> g_CandidatesHeader;
[[vk::binding(23, SCENE_PASS_SET)]] RWStructuredBuffer<CullingCounters> g_Counters;

// Whether something below the node may be drawn.
bool IsNodeNeeded(GpuInstanceData instance, float3 translation, GpuClusterNode node)
{
    return !IsNodeAcceptable(g_Culling, instance, translation, node.center, node.radius, node.maxParentError)
        && IsSphereInView(g_Culling, instance, translation, node.center, node.radius);
}

uint AddClusters(uint instanceIndex, GpuClusterGroup group)
{
    if (group.firstCluster >= g_Limits.clusterCount)
    {
        return group.clusterCount;
    }
    const uint count =
        min(min(group.clusterCount, CLUSTER_MAX_GROUP_CLUSTERS), g_Limits.clusterCount - group.firstCluster);
    uint place;
    const uint fitting = AddManyToWorkQueue(g_CandidatesHeader, g_Limits.candidateCapacity, count, place);
    for (uint i = 0; i < fitting; ++i)
    {
        ClusterWorkItem item;
        item.instance = instanceIndex;
        item.element = group.firstCluster + i;
        g_Candidates[place + i] = item;
    }
    return group.clusterCount - fitting;
}

// Adds the children that are needed to their list. The node itself has already passed its test.
void ExpandNode(uint instanceIndex, GpuInstanceData instance, GpuClusterNode node)
{
    const float3 translation = g_Translations[instanceIndex].xyz;
    const uint childCount = min(node.childCount, CLUSTER_MAX_NODE_CHILDREN);
    uint dropped = 0;
    for (uint i = 0; i < childCount; ++i)
    {
        const uint child = node.firstChild + i;
        if (node.isLeaf != 0)
        {
            if (child >= g_Limits.groupCount)
            {
                ++dropped;
                continue;
            }
            const GpuClusterGroup group = g_ClusterGroups[child];
            if (!IsErrorAcceptable(g_Culling, instance, translation, group.center, group.radius, group.parentError)
                && IsSphereInView(g_Culling, instance, translation, group.center, group.radius))
            {
                dropped += AddClusters(instanceIndex, group);
            }
            continue;
        }
        if (child >= g_Limits.nodeCount)
        {
            ++dropped;
            continue;
        }
        if (IsNodeNeeded(instance, translation, g_ClusterNodes[child]))
        {
            uint place;
            if (AddToWorkQueue(g_NodesHeader, g_Limits.nodeCapacity, place))
            {
                ClusterWorkItem item;
                item.instance = instanceIndex;
                item.element = child;
                g_Nodes[place] = item;
            }
            else
            {
                ++dropped;
            }
        }
    }
    if (dropped != 0)
    {
        InterlockedAdd(g_Counters[0].droppedItems, dropped);
    }
}

// The roots, from the list of renderer::InstanceCulling.
[numthreads(WORK_QUEUE_GROUP_SIZE, 1, 1)]
void RootCS(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= min(g_InputHeader[0].itemCount, g_Limits.inputCapacity))
    {
        return;
    }
    const uint instanceIndex = g_InputInstances[id.x];
    if (instanceIndex >= g_Limits.instanceCount)
    {
        return;
    }
    const GpuInstanceData instance = g_Instances[instanceIndex];
    if (instance.mesh >= g_Limits.meshCount)
    {
        return;
    }
    const uint root = g_Meshes[instance.mesh].firstNode;
    if (root >= g_Limits.nodeCount) // Also MESH_NO_CLUSTERS.
    {
        return;
    }
    const GpuClusterNode node = g_ClusterNodes[root];
    if (IsNodeNeeded(instance, g_Translations[instanceIndex].xyz, node))
    {
        ExpandNode(instanceIndex, instance, node);
    }
}

// The nodes of a level, from the list that the previous one filled with items inside of the tables.
[numthreads(WORK_QUEUE_GROUP_SIZE, 1, 1)]
void NodeCS(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= min(g_InputHeader[0].itemCount, g_Limits.inputCapacity))
    {
        return;
    }
    const ClusterWorkItem item = g_InputNodes[id.x];
    ExpandNode(item.instance, g_Instances[item.instance], g_ClusterNodes[item.element]);
}
