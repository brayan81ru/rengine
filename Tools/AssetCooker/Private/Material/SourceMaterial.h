#pragma once

#include <Material/MaterialOptionValue.h>
#include <Material/SourceParameter.h>
#include <Material/SourceTexture.h>

#include <RealityCore/Formats/MaterialBlendMode.h>

#include <optional>
#include <string>
#include <vector>

namespace reality::cooker
{

// The content of a .rmaterial (a master) or a .rmatinst (an instance). See docs/formats/rmaterial.md.
struct SourceMaterial
{
    bool isInstance = false;
    std::string shader; // Of a master. Not empty.
    core::MaterialBlendMode blendMode = core::MaterialBlendMode::Opaque; // Of a master.
    bool twoSided = false; // Of a master.
    std::string parent; // Of an instance: the asset path of a .rmat. Not empty.
    std::optional<float> alphaCutoff; // Finite, not negative.
    std::vector<MaterialOptionValue> options; // Of a master.
    std::vector<SourceParameter> parameters;
    std::vector<SourceTexture> textures;
};

} // namespace reality::cooker
