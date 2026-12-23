#pragma once

namespace reality::core
{

class MaterialShaderRegistry;

// The shader bases and material shaders of the engine. The runtime, the cooker and the editor register the same ones.
// Each ticket of a Core_ shader for meshes adds its own here.
//
// For now only Core_PBR, a base and a material shader with that name:
// - Surface: baseColor (Float3, 0.5), opacity (Float, 1), normal (Float3, 0 0 1, in tangent space), roughness (Float,
//   0.5), metallic (Float, 0), reflectance (Float, 0.5), occlusion (Float, 1), emission (Float3, 0, in cd/m2).
// - Parameters and textures: those of CorePbrMaterial, with its defaults, and the parameter Reflectance (Float, 0.5).
class CoreMaterialShaders
{
public:
    CoreMaterialShaders() = delete;

    // registry: not frozen, and without any of these names (asserted).
    static void Register(MaterialShaderRegistry& registry);
};

} // namespace reality::core
