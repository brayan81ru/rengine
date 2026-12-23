#pragma once

#include <RealityCore/Material/SurfaceFieldDesc.h>

#include <string>
#include <vector>

namespace reality::core
{

// A shader base for meshes: everything of a shader except the material. It owns the vertices, the passes, how the
// surface is stored in the G-buffer and how it is lit. A MaterialShaderDesc only fills its surface.
//
// Every base is deferred and can be Opaque, Masked or Dithered: those three are the same shader. Which HLSL functions it
// must define is in docs/architecture/materials.md. Sprites, text, particles and decals do not go through here: they
// have other vertices and passes.
struct ShaderBaseDesc
{
    // The field that every base must have, of type Float: the alpha that Masked and Dithered compare, and the coverage
    // of Blend. The depth prepass only uses this one.
    static constexpr const char* kOpacityField = "opacity";

    std::string m_name; // Such as "Core_PBR". Unique among the bases.
    std::string m_include; // From Shaders/, with extension, such as "Core_PBR/ShaderBase.hlsli". For generated code.

    // Every member of MaterialSurface, in its order: what a material can write, and the only thing.
    std::vector<SurfaceFieldDesc> m_surfaceFields;

    // rendercore::ShaderKey::path of the vertex stages of the deferred passes, with the entry points mainVS, clusterVS
    // and clusterMS. A base only needs its own to move the vertices, such as vegetation with wind.
    std::string m_vertexShader = "GBuffer/Mesh";

    // The path of the pixel shader, with entry point mainPS, that lights the pixels of this base in the G-buffer. With
    // the default one the base has the shading model of Core_PBR and adds no pass. See renderer::MaterialPrograms.
    std::string m_lightingShader = "Lighting/DeferredLighting";

    // Also writes GBuffer::customData, for what the standard G-buffer does not have. It is drawn in a pass of its own.
    // Requires its own m_lightingShader, because the standard one would ignore it.
    bool m_hasCustomData = false;

    // Has forwardPS, so its materials can be MaterialBlendMode::Blend. Otherwise those are drawn as Opaque, with a
    // warning.
    bool m_canBlend = true;
    std::string m_forwardVertexShader = "ForwardPlus/Translucent"; // Entry point mainVS. Ignored without m_canBlend.
};

} // namespace reality::core
