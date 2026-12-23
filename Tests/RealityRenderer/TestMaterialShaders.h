#pragma once

#include <RealityCore/Material/MaterialShaderDesc.h>
#include <RealityCore/Material/ShaderBaseDesc.h>

namespace reality::core
{
class MaterialShaderRegistry;
}

// Material shaders that the renderer does not know, to test that registering them is enough. Their HLSL is in
// Shaders/Test/<Flat|Stripes>.
class TestMaterialShaders
{
public:
    TestMaterialShaders() = delete;

    // A base with a shading model of its own, which shows a color as it is. It cannot blend.
    static constexpr const char* kFlat = "Test_Flat";
    // On Core_PBR: it emits a color in vertical stripes, from an option. The other one is the same shader without it.
    static constexpr const char* kStripes = "Test_Stripes";
    static constexpr const char* kPlain = "Test_Plain";

    static reality::core::ShaderBaseDesc MakeFlatBase();
    static reality::core::MaterialShaderDesc MakeFlat();
    static reality::core::MaterialShaderDesc MakeStripes();

    // All of them. The registry must have those of core::CoreMaterialShaders and not be frozen.
    static void Register(reality::core::MaterialShaderRegistry& registry);
};
