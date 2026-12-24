// The views of the shadows of the point and spot lights: renderer::LocalShadowDebugPass. With the functions that the image uses.
#include "Common/Fullscreen.hlsli"
#include "Common/Srgb.hlsli"
#include "ForwardPlus/LightGrid.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "GBuffer/GeometricNormal.hlsli"
#include "Lighting/PunctualLight.hlsli"
#include "Scene/View.hlsli"
#include "Shadows/LocalShadows.hlsli"

// ShaderTypes/DebugViewConstants.h: the build fails if their layouts differ.
struct DebugViewConstants
{
    uint view;
    uint isOutputSrgb;
};
[[vk::push_constant]] DebugViewConstants g_Constants;

[[vk::binding(0, 0)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, 0)]] ConstantBuffer<ShadowConstants> g_Shadows;
[[vk::binding(2, 0)]] ConstantBuffer<LightGridConstants> g_LightGrid;
[[vk::binding(3, 0)]] Texture2D<float4> g_BaseColor;
[[vk::binding(4, 0)]] Texture2D<float> g_Depth;
[[vk::binding(5, 0)]] Texture2D<float2> g_Normal;
[[vk::binding(6, 0)]] StructuredBuffer<PunctualLightData> g_PunctualLights;
[[vk::binding(7, 0)]] StructuredBuffer<uint> g_LightCells;
[[vk::binding(8, 0)]] Texture2DArray<float> g_ShadowAtlas;
[[vk::binding(9, 0)]] Texture2DArray<float4> g_ShadowAtlasCeilings;
[[vk::binding(10, 0)]] StructuredBuffer<LocalShadowData> g_LocalShadows;
[[vk::binding(11, 0)]] StructuredBuffer<LocalShadowFaceData> g_LocalShadowFaces;
[[vk::binding(12, 0)]] SamplerState g_PointClamp;

// The values of renderer::SceneDebugView.
static const uint VIEW_TEXELS = 13;
static const uint VIEW_PENUMBRA = 14;
static const uint VIEW_VISIBILITY = 15;
static const uint VIEW_COUNT = 16;
static const uint VIEW_ATLAS = 17;

static const float3 FACE_COLORS[6] = {float3(1.0, 0.1, 0.1), float3(0.1, 1.0, 0.1), float3(0.15, 0.3, 1.0),
                                      float3(1.0, 0.9, 0.1), float3(1.0, 0.2, 1.0), float3(0.1, 1.0, 1.0)};

// Of LocalShadowFaceData::debugState: kept, with something that moves and drawn in this frame.
static const float3 STATE_COLORS[3] = {float3(0.1, 0.8, 0.1), float3(1.0, 0.8, 0.0), float3(1.0, 0.1, 0.1)};
static const uint SIDE_SHIFT = 8; // LocalShadowFaceData::kSideShift.

FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

// From blue, 0, to red, 1.
float3 GetHeat(float place)
{
    return saturate(float3(2.0 * place - 0.5, 1.0 - abs(2.0 * place - 1.0), 1.0 - 2.0 * place));
}

// The first page in a square, over the height of the image. Each tile from where it is read, with a frame of its state.
float3 ShowAtlas(float2 uv)
{
    const float2 place = float2(uv.x * g_View.extent.x / g_View.extent.y, uv.y);
    if (place.x >= 1.0)
    {
        return 0.0;
    }
    float width;
    float height;
    float sliceCount;
    g_ShadowAtlas.GetDimensions(width, height, sliceCount);
    const uint pageCount = max(uint(sliceCount) / 2, 1); // The static slices and then the composed ones.
    const float2 texel = place * width;
    const float frameWidth = 2.0 * width / g_View.extent.y;
    uint count;
    uint stride;
    g_LocalShadowFaces.GetDimensions(count, stride);
    for (uint i = 0; i < count; ++i)
    {
        const LocalShadowFaceData face = g_LocalShadowFaces[i];
        const float halfSide = 0.5 * float(face.debugState >> SIDE_SHIFT);
        const float2 offset = abs(texel - face.center);
        const float inside = halfSide - max(offset.x, offset.y);
        if (halfSide <= 0.0 || face.slice % pageCount != 0 || inside <= 0.0)
        {
            continue;
        }
        if (inside < frameWidth)
        {
            return STATE_COLORS[min(face.debugState & 0xFF, 2)];
        }
        // The depth goes with 1 / z: its square root spreads what is far.
        return 0.05 + 0.95 * sqrt(g_ShadowAtlas.SampleLevel(g_PointClamp, float3(texel / width, face.slice), 0.0));
    }
    return 0.0;
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    const float2 size = g_View.extent;
    const int3 texel = int3(min(uint2(input.uv * size), uint2(size) - 1), 0);
    const float depth = g_Depth.Load(texel);
    float3 value = 0.0;
    bool isColor = true;
    if (g_Constants.view == VIEW_ATLAS)
    {
        value = ShowAtlas(input.uv);
    }
    else if (depth != 0.0)
    {
        const float3 position = GetPositionOnRay(GetPixelRay(g_View, texel.xy + 0.5), depth);
        const float3 shadingNormal = DecodeOctahedral(g_Normal.Load(texel) * 2.0 - 1.0);
        const float3 normal = GetGeometricNormal(g_View, g_Depth, texel.xy, depth, position, shadingNormal);

        // Of the lights with a shadow, the one that would give the most light without it.
        uint shadowCount = 0;
        float strongest = 0.0;
        uint shadow = PUNCTUAL_LIGHT_NO_SHADOW;
        const uint firstWord = GetLightGridFirstWord(
            g_LightGrid, GetLightGridCell(g_LightGrid, uint2(texel.xy), g_View.nearPlane / depth));
        for (uint word = 0; word < g_LightGrid.wordsPerCell; ++word)
        {
            uint mask = g_LightCells[firstWord + word];
            while (mask != 0)
            {
                const PunctualLightData light =
                    g_PunctualLights[word * LIGHT_GRID_LIGHTS_PER_WORD + firstbitlow(mask)];
                mask &= mask - 1;
                const PunctualIncidence incidence = GetPunctualIncidence(light, position, shadingNormal);
                if (incidence.attenuation <= 0.0 || light.shadow == PUNCTUAL_LIGHT_NO_SHADOW)
                {
                    continue;
                }
                ++shadowCount;
                const float illuminance = dot(light.intensity, 1.0) * incidence.attenuation * dot(shadingNormal, incidence.l);
                if (illuminance > strongest)
                {
                    strongest = illuminance;
                    shadow = light.shadow;
                }
            }
        }

        const float3 base = 0.25 + 0.75 * g_BaseColor.Load(texel).rgb;
        if (g_Constants.view == VIEW_COUNT)
        {
            value = shadowCount == 0 ? base * 0.1 : base * GetHeat(saturate((float(shadowCount) - 1.0) / 7.0));
        }
        else if (shadow == PUNCTUAL_LIGHT_NO_SHADOW)
        {
            value = g_Constants.view == VIEW_VISIBILITY ? 0.0 : base * 0.1;
            isColor = g_Constants.view != VIEW_VISIBILITY;
        }
        else if (g_Constants.view == VIEW_TEXELS)
        {
            const LocalShadowData light = g_LocalShadows[shadow];
            value = base * 0.1;
            if (light.faceCount != 0)
            {
                const float3 fromLight = position - light.position;
                const float3 place =
                    float3(dot(fromLight, light.right), dot(fromLight, light.up), dot(fromLight, light.forward));
                for (uint axis = 0; axis < (light.faceCount == 1 ? 1 : 3); ++axis)
                {
                    const LocalShadowFaceChoice choice = ChooseLocalShadowFace(
                        g_Shadows, light, g_LocalShadowFaces[light.firstFace].focal, place, axis);
                    const float3 facePosition = ToFaceSpace(choice.face, place);
                    // Not exactly 1: the division of a GPU rounds.
                    if (choice.weight < 0.999 || facePosition.z <= 0.0)
                    {
                        continue;
                    }
                    const LocalShadowFaceData face = g_LocalShadowFaces[light.firstFace + choice.face];
                    const float2 square =
                        floor(face.center + float2(facePosition.x, -facePosition.y) / facePosition.z * face.focal);
                    value = base * FACE_COLORS[choice.face]
                        * (frac((square.x + square.y) * 0.5) != 0.0 ? 1.0 : 0.25);
                }
            }
        }
        else
        {
            const LocalShadowSample shadowSample =
                GetPunctualShadow(g_Shadows, g_ShadowAtlas, g_ShadowAtlasCeilings, g_LocalShadows, g_LocalShadowFaces,
                                  g_PointClamp, shadow, position, normal, shadingNormal);
            if (g_Constants.view == VIEW_VISIBILITY)
            {
                value = shadowSample.visibility;
                isColor = false;
            }
            else if (shadowSample.penumbra > 0.0 && shadowSample.visibility < 1.0)
            {
                // As in Shadows/ShadowDebug.hlsl: white where it does not fit in the tile, and black where MinRadius limits it.
                const float3 heat = shadowSample.penumbra * g_Shadows.maxRadius <= g_Shadows.minRadius
                    ? 0.0
                    : GetHeat(shadowSample.penumbra);
                value = base * (shadowSample.penumbra >= 0.999 ? 1.0 : heat);
            }
            else
            {
                value = base * 0.25 * shadowSample.visibility;
            }
        }
    }

    // As in GBuffer/DebugView.hlsl.
    value = saturate(value);
    if (g_Constants.isOutputSrgb != 0)
    {
        value = isColor ? value : SrgbToLinear(value);
    }
    else
    {
        value = isColor ? LinearToSrgb(value) : value;
    }
    return float4(value, 1.0);
}
