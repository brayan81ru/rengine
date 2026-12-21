// Proves that the build compiles HLSL to valid SPIR-V. Not used by the runtime.
#include "Test/BuildTest.hlsli"

[[vk::binding(0, 0)]] RWStructuredBuffer<uint> g_Output;

[numthreads(64, 1, 1)]
void main(uint3 dispatchId : SV_DispatchThreadID)
{
    g_Output[dispatchId.x] = BuildTestValue(dispatchId.x);
}
