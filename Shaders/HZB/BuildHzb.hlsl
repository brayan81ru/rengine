// The pyramid of depth: renderer::HzbPass, where it is explained. Each dispatch reads the depth, or the last mip of the
// previous dispatch, and writes up to four mips.
//
// Sources: Greene, Kass and Miller, "Hierarchical Z-Buffer Visibility", SIGGRAPH 1993; several mips for each dispatch
// with the memory of the group, from AMD FidelityFX Single Pass Downsampler, 2020 (the idea, not its code).

// ShaderTypes/HzbConstants.h, where each field is explained: the build fails if their layouts differ.
struct HzbConstants
{
    uint2 sourceExtent;
    uint2 outputExtent;
    uint outputCount;
};
[[vk::push_constant]] HzbConstants g_Constants;

[[vk::binding(0, 0)]] Texture2D<float> g_Source; // The view has only the mip that is read.
// Those from outputCount on are never written.
[[vk::binding(1, 0)]] [[vk::image_format("r32f")]] RWTexture2D<float> g_Output0;
[[vk::binding(2, 0)]] [[vk::image_format("r32f")]] RWTexture2D<float> g_Output1;
[[vk::binding(3, 0)]] [[vk::image_format("r32f")]] RWTexture2D<float> g_Output2;
[[vk::binding(4, 0)]] [[vk::image_format("r32f")]] RWTexture2D<float> g_Output3;

static const uint GROUP_SIZE = 8; // HzbPass.cpp. 2^(MIPS_PER_DISPATCH - 1).
static const uint MIPS_PER_DISPATCH = 4; // HzbPass::kMipsPerDispatch.

static const float NEAREST = 1.0; // Depth is reversed. It does not change a minimum.

groupshared float g_Depths[GROUP_SIZE][GROUP_SIZE];

float LoadSource(uint2 texel)
{
    return all(texel < g_Constants.sourceExtent) ? g_Source.Load(int3(texel, 0)) : NEAREST;
}

void WriteMip(uint mip, uint2 texel, float depth)
{
    if (mip >= g_Constants.outputCount || any(texel >= max(g_Constants.outputExtent >> mip, 1u)))
    {
        return;
    }
    switch (mip)
    {
    case 0:
        g_Output0[texel] = depth;
        break;
    case 1:
        g_Output1[texel] = depth;
        break;
    case 2:
        g_Output2[texel] = depth;
        break;
    default:
        g_Output3[texel] = depth;
        break;
    }
}

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void MainCS(uint3 id : SV_DispatchThreadID, uint3 local : SV_GroupThreadID)
{
    const uint2 corner = id.xy * 2;
    const float depth = min(min(LoadSource(corner), LoadSource(corner + uint2(1, 0))),
                            min(LoadSource(corner + uint2(0, 1)), LoadSource(corner + uint2(1, 1))));
    WriteMip(0, id.xy, depth);
    g_Depths[local.y][local.x] = depth;

    // The top left thread of each 2x2 block, then of each 4x4 and of the whole group, joins the four of the previous mip.
    [unroll]
    for (uint mip = 1; mip < MIPS_PER_DISPATCH; ++mip)
    {
        GroupMemoryBarrierWithGroupSync();
        const uint size = 1u << mip;
        if (all((local.xy & (size - 1)) == 0))
        {
            const uint2 a = local.xy;
            const uint2 b = a + size / 2;
            const float farthest = min(min(g_Depths[a.y][a.x], g_Depths[a.y][b.x]),
                                       min(g_Depths[b.y][a.x], g_Depths[b.y][b.x]));
            WriteMip(mip, id.xy >> mip, farthest);
            g_Depths[a.y][a.x] = farthest;
        }
    }
}
