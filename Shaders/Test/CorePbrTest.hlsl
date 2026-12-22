// Evaluates Core_PBR for each case of a buffer: the tests compare it with Filament. Not used by the runtime.
#include "Lighting/Lighting.hlsli"

struct CorePbrCase
{
    float3 normal;
    float perceptualRoughness;
    float3 view;
    float metallic;
    float3 toLight;
    float reflectance;
    float3 baseColor;
    float cosAngularRadius;
    float3 illuminance;
    float sinAngularRadius;
    float2 dfg;
    float2 reserved;
};

struct CorePbrResult
{
    float3 luminance;
    float distribution;
    float3 dielectricFresnel;
    float visibility;
    float3 metalFresnel;
    float roughness;
    float3 dielectricCompensation;
    float reserved0;
    float3 metalCompensation;
    float reserved1;
    float3 lightDirection;
    float reserved2;
};

[[vk::binding(0, 0)]] StructuredBuffer<CorePbrCase> g_Cases;
[[vk::binding(1, 0)]] RWStructuredBuffer<CorePbrResult> g_Results;

[numthreads(64, 1, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    uint count;
    uint stride;
    g_Cases.GetDimensions(count, stride);
    if (id.x >= count)
    {
        return;
    }
    const CorePbrCase test = g_Cases[id.x];
    const BrdfParameters brdf =
        MakeBrdfParameters(test.baseColor, test.metallic, test.reflectance, test.perceptualRoughness);

    DirectionalLightData light;
    light.toLight = test.toLight;
    light.cosAngularRadius = test.cosAngularRadius;
    light.illuminance = test.illuminance;
    light.sinAngularRadius = test.sinAngularRadius;

    const EnergyCompensation energyCompensation = GetEnergyCompensation(brdf, test.dfg);
    CorePbrResult result = (CorePbrResult)0;
    result.dielectricCompensation = energyCompensation.dielectric;
    result.metalCompensation = energyCompensation.metal;
    result.luminance =
        ShadeDirectionalLight(light, brdf, test.normal, test.view, MixReflectance(brdf, energyCompensation));

    const float NoV = dot(test.normal, test.view);
    const float3 l = GetNearestLightDirection(light, 2.0 * NoV * test.normal - test.view);
    const float3 h = BrdfNormalize(test.view + l);
    result.lightDirection = l;
    result.distribution = DistributionGgx(brdf.roughness, saturate(dot(test.normal, h)), cross(test.normal, h));
    result.visibility =
        VisibilitySmithGgxCorrelated(brdf.roughness, max(NoV, BRDF_MIN_NOV), saturate(dot(test.normal, l)));
    result.dielectricFresnel = FresnelSchlick(brdf.dielectric, saturate(dot(l, h)));
    result.metalFresnel = FresnelSchlick(brdf.metal, saturate(dot(l, h)));
    result.roughness = brdf.roughness;
    g_Results[id.x] = result;
}
