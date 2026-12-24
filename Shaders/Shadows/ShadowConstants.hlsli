#ifndef REALITY_SHADOWS_SHADOW_CONSTANTS_HLSLI
#define REALITY_SHADOWS_SHADOW_CONSTANTS_HLSLI

// ShaderTypes/ShadowCascadeData.h and ShadowConstants.h, where each field is explained: the build fails if their layouts
// differ.
struct ShadowCascadeData
{
    float3 center;
    float radius;
    float texelSize;
    float depthScale;
    float depthOffset;
    uint slice;
};

// The value of renderer::ShadowFilter that is another algorithm.
static const uint SHADOW_FILTER_PCSS = 2;

static const uint SHADOW_CEILING_TILE = 8; // ShadowCeilingPass::kTileTexels, of the first level.
static const uint SHADOW_CEILING_LEVELS = 4; // ShadowCeilingPass::kLevels.
static const uint SHADOW_MAX_CASCADES = 4;
static const uint SHADOW_MAX_SEARCH_SAMPLES = 32;
static const uint SHADOW_MAX_LOCAL_SEARCH_SAMPLES = 48;
static const uint SHADOW_MAX_FILTER_SAMPLES = 64;

struct ShadowConstants
{
    float3 right;
    float tanAngularRadius;
    float3 up;
    float resolution;
    float3 toLight;
    uint cascadeCount;
    ShadowCascadeData cascades[SHADOW_MAX_CASCADES];
    uint filter;
    uint searchSampleCount;
    uint filterSampleCount;
    uint isUsingFarLayer;
    float transition;
    float minRadius;
    float maxRadius;
    float grazingCosine;
    float depthBias;
    float slopeBias;
    float normalBias;
    float maxSlope;
    float receiverError;
    float samplesPerTexel;
    uint localFilterSampleCount;
    float localFaceBlend;
    uint localSearchSampleCount;
    float localMinContribution;
    uint reserved1;
    uint reserved2;
    float4 searchSamples[SHADOW_MAX_SEARCH_SAMPLES];
    float4 localSearchSamples[SHADOW_MAX_LOCAL_SEARCH_SAMPLES];
    float4 filterSamples[SHADOW_MAX_FILTER_SAMPLES];
};

#endif // REALITY_SHADOWS_SHADOW_CONSTANTS_HLSLI
