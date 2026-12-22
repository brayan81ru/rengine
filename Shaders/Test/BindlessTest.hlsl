// Reads every array of Bindless.hlsli by index, for the tests of rhi::BindlessTables. Not used by the
// runtime.
#include "Bindless/Bindless.hlsli"

// The count entries of 2D textures first, and then one of a 2D array, a 3D texture, a cube and a buffer.
[[vk::binding(0, BINDLESS_FIRST_REGULAR_SET)]] StructuredBuffer<uint> g_Indices;
[[vk::binding(1, BINDLESS_FIRST_REGULAR_SET)]] SamplerState g_Sampler;
[[vk::binding(2, BINDLESS_FIRST_REGULAR_SET)]] RWStructuredBuffer<float4> g_Output;

struct Constants
{
    uint count; // Entries of 2D textures.
};
[[vk::push_constant]] Constants g_Constants;

static const uint kExtraCount = 4;

[numthreads(64, 1, 1)]
void main(uint3 dispatchId : SV_DispatchThreadID)
{
    const uint i = dispatchId.x;
    const uint count = g_Constants.count;
    if (i >= count + kExtraCount)
    {
        return;
    }

    const uint index = g_Indices[i];
    float4 value = 0.0;
    if (index != BINDLESS_INVALID_INDEX)
    {
        if (i < count)
        {
            value = BINDLESS_TEXTURE_2D(index).SampleLevel(g_Sampler, 0.5, 0);
        }
        else if (i == count)
        {
            // Second layer.
            value = BINDLESS_TEXTURE_2D_ARRAY(index).SampleLevel(g_Sampler, float3(0.5, 0.5, 1.0), 0);
        }
        else if (i == count + 1)
        {
            // Second of two slices.
            value = BINDLESS_TEXTURE_3D(index).SampleLevel(g_Sampler, float3(0.5, 0.5, 0.75), 0);
        }
        else if (i == count + 2)
        {
            // +X face.
            value = BINDLESS_TEXTURE_CUBE(index).SampleLevel(g_Sampler, float3(1.0, 0.0, 0.0), 0);
        }
        else
        {
            value = asfloat(BINDLESS_BUFFER(index).Load4(0));
        }
    }
    g_Output[i] = value;
}
