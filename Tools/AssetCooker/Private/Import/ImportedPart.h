#pragma once

#include <Import/ImportSlotKey.h>
#include <Import/ImportedCorner.h>
#include <Material/ImportedMaterial.h>

#include <optional>
#include <vector>

namespace reality::cooker
{

// The triangles of a model that share a material: a material slot.
struct ImportedPart
{
    ImportSlotKey key; // Of the slot, across imports.
    std::optional<ImportedMaterial> material; // Empty: the default material of the engine.
    std::vector<ImportedCorner> corners; // Three per triangle.
};

} // namespace reality::cooker
