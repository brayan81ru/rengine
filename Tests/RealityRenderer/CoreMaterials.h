#pragma once

#include "Material/MaterialPrograms.h"

#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityRenderCore/Shaders/GeneratedShaderSource.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>

#include <memory>
#include <span>

// The material shaders of the engine and their programs, for the tests of a part of the renderer.
struct CoreMaterials
{
    // Program 0 is the fallback, so that of Core_PBR is this one.
    static constexpr reality::renderer::MaterialProgramId kCorePbr{1};

    // Without passes nothing is compiled: it needs no device, and every program is ready. Check programs.
    explicit CoreMaterials(std::span<reality::renderer::IMaterialPass* const> passes = {})
    {
        reality::core::CoreMaterialShaders::Register(registry);
        registry.Freeze();
        programs = reality::renderer::MaterialPrograms::Create(registry, passes);
    }

    reality::rendercore::ShaderDirectory noFiles{{}};
    reality::rendercore::GeneratedShaderSource generated{noFiles, "Generated/"};
    reality::core::MaterialShaderRegistry registry;
    std::unique_ptr<reality::renderer::MaterialPrograms> programs;
};
