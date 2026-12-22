#pragma once

#include <Import/ImportedPart.h>

#include <vector>

namespace reality::cooker
{

// A source model with the transforms of its nodes applied.
struct ImportedModel
{
    std::vector<ImportedPart> parts; // Not empty, nor any of them.
    bool hasTexCoords1 = false;
    bool hasColors = false;
};

} // namespace reality::cooker
