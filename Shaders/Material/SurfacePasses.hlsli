// The entry points of every material shader. Included last, after its shader base, its MaterialParameters.hlsli and its
// EvaluateMaterial: see docs/architecture/materials.md. What all the materials have in common is written here.
//
// A shader base without core::ShaderBaseDesc::m_canBlend defines SURFACE_NO_BLEND, and then there is no forwardPS.
#ifndef REALITY_MATERIAL_SURFACE_PASSES_HLSLI
#define REALITY_MATERIAL_SURFACE_PASSES_HLSLI

#include "Material/Velocity.hlsli"

struct EvaluatedMaterial
{
    MaterialInput input;
    MaterialBlockHeader header;
    MaterialSurface surface;
};

EvaluatedMaterial EvaluateMaterialOfPixel(MeshVaryings varyings, bool isFrontFace)
{
    const uint block = varyings.material * MATERIAL_BLOCK_ALIGNMENT;
    EvaluatedMaterial material;
    material.input = MakeMaterialInput(varyings, isFrontFace);
    material.header = LoadMaterialHeader(block);
    material.surface = MakeDefaultMaterialSurface();
    EvaluateMaterial(material.input, LoadMaterialParameters(block), material.surface);
    return material;
}

// The depth of the materials that discard, and nothing else. The compiler removes what opacity does not need.
void maskedPS(MeshVaryings varyings, bool isFrontFace : SV_IsFrontFace)
{
    const EvaluatedMaterial material = EvaluateMaterialOfPixel(varyings, isFrontFace);
    if ((material.header.flags & MATERIAL_FLAG_MASKED) != 0 && material.surface.opacity < material.header.alphaCutoff)
    {
        discard;
    }
}

// It never discards: the test of depth of this pass, Equal, rejects what maskedPS discarded.
GBufferTargets gbufferPS(MeshVaryings varyings, bool isFrontFace : SV_IsFrontFace)
{
    const EvaluatedMaterial material = EvaluateMaterialOfPixel(varyings, isFrontFace);
    GBufferTargets targets = EncodeMaterialSurface(material.input, material.header, material.surface);
    targets.velocity = GetVelocity(varyings);
    return targets;
}

#ifndef SURFACE_NO_BLEND

// Premultiplied. As in glTF, alpha is coverage: it also multiplies the reflections and the emission.
// Source: Porter and Duff, "Compositing Digital Images", SIGGRAPH 1984.
float4 forwardPS(MeshVaryings varyings, bool isFrontFace : SV_IsFrontFace) : SV_Target0
{
    const EvaluatedMaterial material = EvaluateMaterialOfPixel(varyings, isFrontFace);
    const float alpha = saturate(material.surface.opacity);
    return float4(ShadeMaterialSurface(material.input, material.header, material.surface) * alpha, alpha);
}

#endif // SURFACE_NO_BLEND

#endif // REALITY_MATERIAL_SURFACE_PASSES_HLSLI
