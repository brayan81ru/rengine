#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <cstdint>

namespace reality::editor
{

class PropertyEditSession;
class PropertyHandle;

// Writes one slot of engine::MeshComponent::m_materials in each object of the handle, keeping the other slots. The array
// grows up to that slot and never ends in zeros, so that an object that changes nothing saves nothing.
//
// Stateless. Threads: the Game Thread.
class MeshMaterials
{
public:
    MeshMaterials() = delete;

    // materials: the property "Materials". One step of undo; none if nothing changes.
    static void Write(PropertyEditSession& session, const PropertyHandle& materials, std::uint32_t slot,
                      core::AssetId material);
};

} // namespace reality::editor
