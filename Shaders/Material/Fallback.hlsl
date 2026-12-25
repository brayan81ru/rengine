// renderer::MaterialProgramId::Fallback: what is drawn while a pipeline of a material is missing. A flat grey dielectric
// that is always opaque and reads no parameter. Its shading model is 0, whatever the one of the material is: that
// belongs to a surface that this one does not have.
#include "Core_PBR/ShaderBase.hlsli"
#include "Material/Velocity.hlsli"

MaterialBlockHeader MakeFallbackHeader(MeshVaryings varyings)
{
    MaterialBlockHeader header = (MaterialBlockHeader)0;
    header.flags = LoadMaterialHeader(varyings.material * MATERIAL_BLOCK_ALIGNMENT).flags & MATERIAL_FLAG_TWO_SIDED;
    return header;
}

// Of the pipelines that discard: this one never does. It reads the material, which is never this one, because the
// validation layers warn of an output of the vertices that nobody reads.
void maskedPS(MeshVaryings varyings)
{
    if (varyings.material == 0xFFFFFFFF)
    {
        discard;
    }
}

GBufferTargets gbufferPS(MeshVaryings varyings, bool isFrontFace : SV_IsFrontFace)
{
    GBufferTargets targets = EncodeMaterialSurface(MakeMaterialInput(varyings, isFrontFace),
                                                   MakeFallbackHeader(varyings), MakeDefaultMaterialSurface());
    targets.velocity = GetVelocity(varyings);
    return targets;
}

float4 forwardPS(MeshVaryings varyings, bool isFrontFace : SV_IsFrontFace) : SV_Target0
{
    return float4(ShadeMaterialSurface(MakeMaterialInput(varyings, isFrontFace), MakeFallbackHeader(varyings),
                                       MakeDefaultMaterialSurface()),
                  1.0);
}
