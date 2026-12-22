#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/FileString.h>

#include <cstddef>
#include <type_traits>

namespace reality::core
{

// A material used by the submeshes of a mesh. An instance of the mesh may replace it by slot.
// See MeshSection::MaterialSlots.
struct MeshMaterialSlot
{
    AssetId m_material; // Default .rmat. Zero: the default material of the engine.
    FileString m_name; // As in the source asset. It may be empty or repeated.
};

static_assert(sizeof(MeshMaterialSlot) == 16);
static_assert(alignof(MeshMaterialSlot) == 8);
static_assert(offsetof(MeshMaterialSlot, m_name) == 8);
static_assert(std::is_trivially_copyable_v<MeshMaterialSlot> && std::is_standard_layout_v<MeshMaterialSlot>);
static_assert(std::has_unique_object_representations_v<MeshMaterialSlot>);

} // namespace reality::core
