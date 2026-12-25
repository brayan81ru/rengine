#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <cstdint>

namespace reality::editor
{

// A row of the hierarchy. See HierarchyModel.
struct HierarchyRow
{
    engine::SceneEntityId m_id{};
    engine::Entity m_entity{}; // Only valid during the frame of the Update.
    engine::SceneEntityId m_parent{}; // Zero if it has none.
    std::uint32_t m_depth = 0; // 0: without parent.
    bool m_hasChildren = false; // That pass the filter, if there is one.
    bool m_isOpen = false;
};

} // namespace reality::editor
