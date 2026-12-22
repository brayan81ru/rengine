#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <string>

namespace reality::cooker
{

// A material slot of a mesh, as core::MeshMaterialSlot.
struct MeshSlot
{
    core::AssetId material; // Zero: the default material.
    std::string name; // Valid UTF-8, may be empty.
};

} // namespace reality::cooker
