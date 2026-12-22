// Which instances are drawn, and with which level of detail: renderer::InstanceCulling, where the steps are explained.
// renderer::CpuCulling does the same, and the tests compare them.
//
// Source: Haar and Aaltonen, "GPU-Driven Rendering Pipelines", SIGGRAPH 2015.
#include "Culling/Counters.hlsli"
#include "Culling/Culling.hlsli"
#include "Culling/LodMetric.hlsli"
#include "Scene/Draw.hlsli"
#include "Scene/SceneBindings.hlsli"

// nvrhi::DrawIndexedIndirectArguments: the build fails if their layouts differ.
struct DrawArguments
{
    uint indexCount;
    uint instanceCount;
    uint startIndexLocation;
    int baseVertexLocation;
    uint startInstanceLocation;
};

// ShaderTypes/InstanceCullingLimits.h, where it is explained.
struct InstanceCullingLimits
{
    uint commandCount;
    uint visibleDrawCount;
    uint drawCount;
    uint batchCount;
    uint meshCount;
    uint lodCount;
};
[[vk::push_constant]] InstanceCullingLimits g_Limits;

[[vk::binding(16, SCENE_PASS_SET)]] ConstantBuffer<CullingConstants> g_Culling;
[[vk::binding(17, SCENE_PASS_SET)]] RWStructuredBuffer<DrawArguments> g_Commands;
[[vk::binding(18, SCENE_PASS_SET)]] RWStructuredBuffer<VisibleDraw> g_VisibleDraws;
[[vk::binding(19, SCENE_PASS_SET)]] RWStructuredBuffer<CullingCounters> g_Counters;

static const uint THREAD_COUNT = 64;
static const uint MAX_GROUPS_X = 65535; // InstanceCulling.cpp: what Vulkan guarantees for each dimension.
static const uint MAX_LOD_COUNT = 8; // core::MeshFormat::kMaxLodCount.

uint ChooseLod(GpuMeshData mesh, GpuInstanceData instance, CullingBounds bounds)
{
    const uint count = clamp(mesh.lodCount, 1u, MAX_LOD_COUNT);
    if (g_Culling.forcedLod >= 0)
    {
        return min(uint(g_Culling.forcedLod), count - 1);
    }
    const float3 e = instance.boundsExtents;
    precise const float radius = sqrt(e.x * e.x + e.y * e.y + e.z * e.z) * instance.maxScale;
    const float distance = GetLodDistance(bounds.center, radius, g_Culling.minDistance);
    for (uint lod = count - 1; lod > 0; --lod)
    {
        const uint index = mesh.firstLod + lod;
        if (index < g_Limits.lodCount
            && IsLodAcceptable(g_Lods[index].error, instance.maxScale, g_Culling.errorScale, distance))
        {
            return lod;
        }
    }
    return 0;
}

// Adds the draw to the range of its command. False if it does not fit, or if there is no such command.
bool AddVisibleDraw(uint batch, VisibleDraw draw, inout uint triangles)
{
    if (batch >= g_Limits.batchCount)
    {
        return false;
    }
    const uint command = g_CommandIndices[batch];
    if (command >= g_Limits.commandCount)
    {
        return false;
    }
    // The ranges follow one another, in the order of the commands. Only instanceCount changes.
    const uint first = g_Commands[command].startInstanceLocation;
    const uint next = command + 1;
    const uint last = g_Limits.visibleDrawCount;
    const uint end = min(next < g_Limits.commandCount ? g_Commands[next].startInstanceLocation : last, last);
    const uint capacity = end - min(first, end);

    uint place;
    InterlockedAdd(g_Commands[command].instanceCount, 1u, place);
    if (place >= capacity)
    {
        // Taken back, so that the command never draws beyond its range. The count cannot go below the capacity again,
        // because all the places are taken.
        InterlockedAdd(g_Commands[command].instanceCount, 0xFFFFFFFFu);
        return false;
    }
    g_VisibleDraws[first + place] = draw;
    triangles += g_Commands[command].indexCount / 3;
    return true;
}

void DrawInstance(uint instanceIndex, GpuInstanceData instance, CullingBounds bounds, inout uint triangles,
                  inout uint dropped)
{
    if (instance.mesh >= g_Limits.meshCount)
    {
        ++dropped;
        return;
    }
    const GpuMeshData mesh = g_Meshes[instance.mesh];
    const uint lodIndex = mesh.firstLod + ChooseLod(mesh, instance, bounds);
    if (lodIndex >= g_Limits.lodCount)
    {
        ++dropped;
        return;
    }
    const GpuLodData lod = g_Lods[lodIndex];
    const uint firstDraw = instance.firstDraw + lod.firstSubmesh;
    const uint drawCount = min(lod.submeshCount, g_Limits.drawCount - min(firstDraw, g_Limits.drawCount));
    dropped += lod.submeshCount - drawCount;
    for (uint i = 0; i < drawCount; ++i)
    {
        const InstanceDrawData draw = g_InstanceDraws[firstDraw + i];
        if (draw.batch == INSTANCE_DRAW_NOT_OPAQUE)
        {
            continue;
        }
        VisibleDraw visible;
        visible.instance = instanceIndex;
        visible.material = draw.material;
        visible.lod = lodIndex;
        dropped += AddVisibleDraw(draw.batch, visible, triangles) ? 0u : 1u;
    }
}

[numthreads(THREAD_COUNT, 1, 1)]
void AllCS(uint3 group : SV_GroupID, uint thread : SV_GroupIndex)
{
    const uint index = (group.y * MAX_GROUPS_X + group.x) * THREAD_COUNT + thread;
    if (index >= g_Culling.instanceCount)
    {
        return;
    }
    const GpuInstanceData instance = g_Instances[index];
    if ((instance.flags & g_Culling.requiredFlags) != g_Culling.requiredFlags)
    {
        return; // Not of this view, or a free slot.
    }
    InterlockedAdd(g_Counters[0].instances, 1u);

    const CullingBounds bounds = TransformBounds(instance.localToWorld, g_Translations[index].xyz, instance.boundsCenter,
                                                 instance.boundsExtents);
    if ((g_Culling.options & CULLING_OPTION_FRUSTUM) != 0 && !IsInFrustum(g_Culling.frustumPlanes, bounds))
    {
        InterlockedAdd(g_Counters[0].frustumCulledInstances, 1u);
        return;
    }
    InterlockedAdd(g_Counters[0].visibleInstances, 1u);

    uint triangles = 0;
    uint dropped = 0;
    DrawInstance(index, instance, bounds, triangles, dropped);
    InterlockedAdd(g_Counters[0].triangles, triangles);
    if (dropped != 0)
    {
        InterlockedAdd(g_Counters[0].droppedItems, dropped);
    }
}
