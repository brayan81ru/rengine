// The second step of renderer::ClusterCulling: which clusters are drawn.
//
// Sources: Karis, Stubbe and Wihlidal, "A Deep Dive into Nanite Virtualized Geometry", SIGGRAPH 2021, for the choice of
// the level; Kapoulkine, meshopt_computeMeshletBounds of meshoptimizer, for the test of the cone.
#include "Culling/Counters.hlsli"
#include "Culling/Hzb.hlsli"
#include "Culling/WorkQueue.hlsli"
#include "Meshlets/ClusterQueue.hlsli"
#include "Meshlets/ClusterTests.hlsli"
#include "Scene/SceneBindings.hlsli"

[[vk::push_constant]] ClusterCullingLimits g_Limits;

[[vk::binding(16, SCENE_PASS_SET)]] ConstantBuffer<CullingConstants> g_Culling;
[[vk::binding(17, SCENE_PASS_SET)]] StructuredBuffer<ClusterWorkItem> g_Candidates;
[[vk::binding(18, SCENE_PASS_SET)]] StructuredBuffer<WorkQueueHeader> g_CandidatesHeader;
[[vk::binding(19, SCENE_PASS_SET)]] RWStructuredBuffer<ClusterWorkItem> g_Visible; // In any order.
[[vk::binding(20, SCENE_PASS_SET)]] RWStructuredBuffer<WorkQueueHeader> g_VisibleHeader;
[[vk::binding(21, SCENE_PASS_SET)]] RWStructuredBuffer<ClusterBucketCount> g_BucketCounts; // Of what is in g_Visible.
[[vk::binding(22, SCENE_PASS_SET)]] RWStructuredBuffer<CullingCounters> g_Counters;
[[vk::binding(23, SCENE_PASS_SET)]] Texture2D<float> g_Hzb; // Of FirstCS and SecondCS.
[[vk::binding(24, SCENE_PASS_SET)]] RWStructuredBuffer<ClusterWorkItem> g_Deferred; // Of FirstCS.
[[vk::binding(25, SCENE_PASS_SET)]] RWStructuredBuffer<WorkQueueHeader> g_DeferredHeader; // Of FirstCS.

// What the threads of a group count, so that each group adds to the buffers once.
groupshared uint gs_Culled;
groupshared uint gs_Occluded;
groupshared uint gs_Visible;
groupshared uint gs_Triangles;
groupshared uint gs_Dropped;
groupshared uint gs_BucketClusters[CLUSTER_BUCKET_COUNT];
groupshared uint gs_BucketTriangles[CLUSTER_BUCKET_COUNT];

struct Candidate
{
    ClusterWorkItem item;
    GpuInstanceData instance;
    float3 translation;
    GpuCluster cluster;
    uint bucket;
};

// False if there is no such candidate, or if it is not of the chosen level or its material blends.
bool LoadCandidate(uint index, out Candidate candidate)
{
    candidate = (Candidate)0;
    if (index >= min(g_CandidatesHeader[0].itemCount, g_Limits.inputCapacity))
    {
        return false;
    }
    candidate.item = g_Candidates[index]; // The traversal has checked that both are in their tables.
    candidate.instance = g_Instances[candidate.item.instance];
    candidate.translation = g_Translations[candidate.item.instance].xyz;
    candidate.cluster = g_Clusters[candidate.item.element];
    const uint draw = candidate.instance.firstDraw + candidate.cluster.submesh;
    if (draw >= g_Limits.drawCount)
    {
        return false;
    }
    candidate.bucket = g_InstanceDraws[draw].bucket;
    if (candidate.bucket >= CLUSTER_BUCKET_COUNT) // INSTANCE_DRAW_NOT_OPAQUE.
    {
        return false;
    }
    const GpuCluster cluster = candidate.cluster;
    return IsErrorAcceptable(g_Culling, candidate.instance, candidate.translation, cluster.lodCenter, cluster.lodRadius,
                             cluster.lodError);
}

// Whether all the triangles are seen from behind. In the space of the mesh, where the cone is right also with scales that
// are not uniform: a plane has the same points in front of it before and after the matrix.
bool IsSeenFromBehind(Candidate candidate)
{
    const uint cone = candidate.cluster.cone;
    const float cutoff = float(int(cone) >> 24) / 127.0;
    if ((candidate.bucket & CLUSTER_BUCKET_TWO_SIDED) != 0 || cutoff >= 1.0)
    {
        return false;
    }
    // The inverse is the transpose of the cofactors, which are divided by some positive factor, between a determinant
    // that has the same factor.
    const float4 rows[3] = candidate.instance.localToWorld;
    const float4 cofactors[3] = candidate.instance.normalToWorld;
    const float determinant = dot(rows[0].xyz, cofactors[0].xyz);
    const float3 t = candidate.translation;
    const float3 camera = -(cofactors[0].xyz * t.x + cofactors[1].xyz * t.y + cofactors[2].xyz * t.z) / determinant;
    const float3 axis = float3(int3(cone << 24, cone << 16, cone << 8) >> 24) / 127.0;
    const float3 view = candidate.cluster.boundsCenter - camera;
    const float distance = length(view);
    // Something is left for the rounding. False with a determinant of zero: nothing is greater than infinity or NaN.
    return dot(view, axis) > cutoff * distance + candidate.cluster.boundsRadius + 1e-4 * distance;
}

bool IsInView(Candidate candidate)
{
    return IsSphereInView(g_Culling, candidate.instance, candidate.translation, candidate.cluster.boundsCenter,
                          candidate.cluster.boundsRadius)
        && ((g_Limits.options & CLUSTER_OPTION_CONE) == 0 || !IsSeenFromBehind(candidate));
}

bool IsHidden(Candidate candidate)
{
    return IsHiddenByHzb(g_Hzb, g_Culling.hzbViewProjection, g_Culling.hzbDepthExtent,
                         GetSphereBounds(candidate.instance, candidate.translation, candidate.cluster.boundsCenter,
                                         candidate.cluster.boundsRadius));
}

void AddVisible(Candidate candidate)
{
    InterlockedAdd(gs_Visible, 1u);
    uint place;
    if (!AddToWorkQueue(g_VisibleHeader, g_Limits.visibleCapacity, place))
    {
        InterlockedAdd(gs_Dropped, 1u);
        return;
    }
    g_Visible[place] = candidate.item;
    const uint triangles = GetClusterTriangleCount(candidate.cluster);
    InterlockedAdd(gs_Triangles, triangles);
    InterlockedAdd(gs_BucketClusters[candidate.bucket], 1u);
    InterlockedAdd(gs_BucketTriangles[candidate.bucket], triangles);
}

void ClearCounts(uint thread)
{
    if (thread == 0)
    {
        gs_Culled = 0;
        gs_Occluded = 0;
        gs_Visible = 0;
        gs_Triangles = 0;
        gs_Dropped = 0;
    }
    if (thread < CLUSTER_BUCKET_COUNT)
    {
        gs_BucketClusters[thread] = 0;
        gs_BucketTriangles[thread] = 0;
    }
}

void AddCounts(uint thread)
{
    if (thread == 0)
    {
        const uint clusters = gs_Culled + gs_Occluded + gs_Visible;
        if (clusters != 0)
        {
            InterlockedAdd(g_Counters[0].clusters, clusters);
            InterlockedAdd(g_Counters[0].culledClusters, gs_Culled);
            InterlockedAdd(g_Counters[0].occludedClusters, gs_Occluded);
            InterlockedAdd(g_Counters[0].visibleClusters, gs_Visible);
            InterlockedAdd(g_Counters[0].triangles, gs_Triangles);
        }
        if (gs_Dropped != 0)
        {
            InterlockedAdd(g_Counters[0].droppedItems, gs_Dropped);
        }
    }
    if (thread < CLUSTER_BUCKET_COUNT && gs_BucketClusters[thread] != 0)
    {
        InterlockedAdd(g_BucketCounts[thread].clusters, gs_BucketClusters[thread]);
        InterlockedAdd(g_BucketCounts[thread].triangles, gs_BucketTriangles[thread]);
    }
}

// Without HZB.
[numthreads(WORK_QUEUE_GROUP_SIZE, 1, 1)]
void AllCS(uint3 id : SV_DispatchThreadID, uint thread : SV_GroupIndex)
{
    ClearCounts(thread);
    GroupMemoryBarrierWithGroupSync();
    Candidate candidate;
    if (LoadCandidate(id.x, candidate))
    {
        if (IsInView(candidate))
        {
            AddVisible(candidate);
        }
        else
        {
            InterlockedAdd(gs_Culled, 1u);
        }
    }
    GroupMemoryBarrierWithGroupSync();
    AddCounts(thread);
}

// CullingPhase::First, against the HZB of the previous frame.
[numthreads(WORK_QUEUE_GROUP_SIZE, 1, 1)]
void FirstCS(uint3 id : SV_DispatchThreadID, uint thread : SV_GroupIndex)
{
    ClearCounts(thread);
    GroupMemoryBarrierWithGroupSync();
    Candidate candidate;
    if (LoadCandidate(id.x, candidate))
    {
        uint place;
        if (!IsInView(candidate))
        {
            InterlockedAdd(gs_Culled, 1u);
        }
        // Without room for it, it is drawn: that is never wrong.
        else if (IsHidden(candidate) && AddToWorkQueue(g_DeferredHeader, g_Limits.deferredCapacity, place))
        {
            g_Deferred[place] = candidate.item;
        }
        else
        {
            AddVisible(candidate);
        }
    }
    GroupMemoryBarrierWithGroupSync();
    AddCounts(thread);
}

// CullingPhase::Second, against the HZB of this frame: the clusters of the instances that the first one deferred and,
// with CLUSTER_OPTION_RETEST, those that it deferred themselves, which have already passed the other tests.
[numthreads(WORK_QUEUE_GROUP_SIZE, 1, 1)]
void SecondCS(uint3 id : SV_DispatchThreadID, uint thread : SV_GroupIndex)
{
    ClearCounts(thread);
    GroupMemoryBarrierWithGroupSync();
    Candidate candidate;
    if (LoadCandidate(id.x, candidate))
    {
        if ((g_Limits.options & CLUSTER_OPTION_RETEST) == 0 && !IsInView(candidate))
        {
            InterlockedAdd(gs_Culled, 1u);
        }
        else if (IsHidden(candidate))
        {
            InterlockedAdd(gs_Occluded, 1u);
        }
        else
        {
            AddVisible(candidate);
        }
    }
    GroupMemoryBarrierWithGroupSync();
    AddCounts(thread);
}
