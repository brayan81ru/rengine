#pragma once

#include <Material/BoundTexture.h>
#include <Material/ImportedMaterial.h>

#include <string>
#include <vector>

namespace reality::cooker
{

// A material that is written once every texture has its path.
struct PendingMaterial
{
    std::string path; // Logical path of its .rmat.
    ImportedMaterial material;
    std::vector<BoundTexture> textures;
};

} // namespace reality::cooker
