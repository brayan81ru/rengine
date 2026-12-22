#pragma once

#include "Environment/EnvironmentTextures.h"
#include "ShaderTypes/EnvironmentConstants.h"

#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderer/Scene/DirectionalLightProxy.h>

#include <span>

namespace reality::renderer
{

// The light that LightingPass applies to the G-buffer.
struct LightingInputs
{
    std::span<const DirectionalLightProxy> directionalLights; // Only used while the pass is declared.
    float exposure = 1.0f; // RelativeCamera::exposure.

    rendercore::RdgTextureId dfg = rendercore::RdgTextureId::Invalid; // Of DfgLut. Required.

    // Of EnvironmentMaps.
    EnvironmentTextures environmentTextures;
    EnvironmentConstants environment;
};

} // namespace reality::renderer
