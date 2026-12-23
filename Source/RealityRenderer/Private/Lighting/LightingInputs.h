#pragma once

#include "Environment/EnvironmentTextures.h"
#include "ForwardPlus/LightGridView.h"
#include "ShaderTypes/EnvironmentConstants.h"
#include "Shadows/LocalShadowView.h"
#include "Shadows/ShadowView.h"

#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderer/Scene/DirectionalLightProxy.h>

#include <cstddef>
#include <optional>
#include <span>

namespace reality::renderer
{

// The light that LightingPass applies to the G-buffer, and ForwardPass to the translucent surfaces.
struct LightingInputs
{
    std::span<const DirectionalLightProxy> directionalLights; // Only used while the pass is declared.
    float exposure = 1.0f; // RelativeCamera::exposure.

    rendercore::RdgTextureId dfg = rendercore::RdgTextureId::Invalid; // Of DfgLut. Required.

    // Of EnvironmentMaps.
    EnvironmentTextures environmentTextures;
    EnvironmentConstants environment;

    // Of LightGrid. Required, also when there are no lights.
    LightGridView lightGrid;

    // Which of directionalLights has shadows, and they. Both are required, also without shadows.
    std::optional<std::size_t> shadowedLight;
    rendercore::RdgTextureId sunVisibility = rendercore::RdgTextureId::Invalid; // Of ShadowMaskPass, for the G-buffer.
    // Of CascadedShadows. The maps are for the translucent surfaces; the constants, for every point and spot light too.
    ShadowView shadows;
    LocalShadowView localShadows; // Of LocalShadows. Required, also without shadows.
};

} // namespace reality::renderer
