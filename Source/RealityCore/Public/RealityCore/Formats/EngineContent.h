#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <string_view>

namespace reality::core
{

// Assets of Content/, which the engine gives every project, that its own code names.
struct EngineContent
{
    // What an object without a material shows: a grid of 1 m for each repeat of the texture coordinates. From the previous
    // editor of the author (C) Brayan Rivas. An export has it only if some mesh needs it.
    static constexpr std::string_view kDefaultMaterialPath = "Engine/Materials/DefaultGrid.rmat";
    static constexpr AssetId kDefaultMaterial = AssetId::FromPath(kDefaultMaterialPath);
};

} // namespace reality::core
