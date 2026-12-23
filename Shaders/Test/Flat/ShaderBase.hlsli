// A shader base registered only by the tests of the renderer: a color that does not need light, which goes through the
// G-buffer to a shading model of its own. It cannot blend.
#ifndef REALITY_TEST_FLAT_SHADER_BASE_HLSLI
#define REALITY_TEST_FLAT_SHADER_BASE_HLSLI

#include "GBuffer/GBuffer.hlsli"
#include "Material/MaterialInput.hlsli"

#define SURFACE_NO_BLEND

struct MaterialSurface
{
    float3 color; // [0, 1].
    float opacity;
};

MaterialSurface MakeDefaultMaterialSurface()
{
    MaterialSurface surface;
    surface.color = float3(1.0, 0.0, 1.0);
    surface.opacity = 1.0;
    return surface;
}

GBufferTargets EncodeMaterialSurface(MaterialInput input, MaterialBlockHeader header, MaterialSurface surface)
{
    Surface stored = (Surface)0;
    stored.baseColor = surface.color;
    stored.normal = GetWorldNormal(input, header, float3(0.0, 0.0, 1.0));
    return EncodeGBuffer(stored, 0.0, header.shadingModel);
}

#endif // REALITY_TEST_FLAT_SHADER_BASE_HLSLI
