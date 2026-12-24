// Four rays towards -Z, for the tests of the TLAS of a scene: what the shaders find at a hit. Not used by the runtime.
[[vk::binding(0, 0)]] RaytracingAccelerationStructure g_Scene;
[[vk::binding(1, 0)]] RWStructuredBuffer<uint> g_Hits;

// Ray i starts at (5 i, 0.013, 1), and leaves 0 if it hits nothing. Otherwise:
//   bits 0 to 11: InstanceID() + 1
//   bits 12 to 15: GeometryIndex()
//   bit 16: the shader had to decide whether the triangle is opaque
//   bit 17: front face
//   bits 24 to 31: PrimitiveIndex()
[numthreads(4, 1, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    RayDesc ray;
    ray.Origin = float3(5.0 * id.x, 0.013, 1.0);
    ray.Direction = float3(0.0, 0.0, -1.0);
    ray.TMin = 0.0;
    ray.TMax = 10.0;

    bool isCandidate = false;
    RayQuery<RAY_FLAG_NONE> query;
    query.TraceRayInline(g_Scene, RAY_FLAG_NONE, 0xFF, ray);
    while (query.Proceed())
    {
        isCandidate = true;
        query.CommitNonOpaqueTriangleHit();
    }
    uint hit = 0;
    if (query.CommittedStatus() == COMMITTED_TRIANGLE_HIT)
    {
        hit = (query.CommittedInstanceID() + 1) | (query.CommittedGeometryIndex() << 12) | (isCandidate ? 1u << 16 : 0u)
            | (query.CommittedTriangleFrontFace() ? 1u << 17 : 0u) | (query.CommittedPrimitiveIndex() << 24);
    }
    g_Hits[id.x] = hit;
}
