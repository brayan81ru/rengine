// Four rays towards -Z, for the tests of the acceleration structures. Not used by the runtime.
[[vk::binding(0, 0)]] RaytracingAccelerationStructure g_Scene;
[[vk::binding(1, 0)]] RWStructuredBuffer<uint> g_Hits;

// Ray i starts at (5 i, 0.013, 1), and leaves InstanceID() + 1 of what it hits, or 0.
[numthreads(4, 1, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    RayDesc ray;
    ray.Origin = float3(5.0 * id.x, 0.013, 1.0);
    ray.Direction = float3(0.0, 0.0, -1.0);
    ray.TMin = 0.0;
    ray.TMax = 10.0;

    RayQuery<RAY_FLAG_FORCE_OPAQUE> query;
    query.TraceRayInline(g_Scene, RAY_FLAG_NONE, 0xFF, ray);
    query.Proceed();
    g_Hits[id.x] = query.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? query.CommittedInstanceID() + 1 : 0;
}
