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
    float3 fresnel;
    float visibility;
    float3 energyCompensation;
    float roughness;
    float3 specularDirection;
    float f90;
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

    CorePbrResult result;
    result.energyCompensation = GetEnergyCompensation(brdf.f0, test.dfg);
    result.luminance = ShadeDirectionalLight(light, brdf, test.normal, test.view, result.energyCompensation);

    const float NoV = dot(test.normal, test.view);
    const float3 l = GetSpecularLightDirection(light, 2.0 * NoV * test.normal - test.view);
    const float3 h = BrdfNormalize(test.view + l);
    result.specularDirection = l;
    result.distribution = DistributionGgx(brdf.roughness, saturate(dot(test.normal, h)), cross(test.normal, h));
    result.visibility =
        VisibilitySmithGgxCorrelated(brdf.roughness, max(NoV, BRDF_MIN_NOV), saturate(dot(test.normal, l)));
    result.fresnel = FresnelSchlick(brdf.f0, brdf.f90, saturate(dot(l, h)));
    result.roughness = brdf.roughness;
    result.f90 = brdf.f90;
    g_Results[id.x] = result;
}
