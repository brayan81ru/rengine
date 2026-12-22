#pragma once

#include <RealityCore/Math/WorldTransform.h>

namespace reality::engine
{

// Transform of an entity in the world, computed by TransformHierarchy::Update. Not saved.
//
// It is the one to iterate in PreRender and in the extraction of proxies. In the other phases it may be the one of
// the previous frame: use TransformHierarchy::GetWorld.
//
// Written only by TransformHierarchy. Threads: see World.
class WorldTransformComponent
{
public:
    const core::WorldTransform& Get() const noexcept { return m_world; }

    // Whether it, or an ancestor, changed after the last Update.
    bool IsDirty() const noexcept { return m_isDirty; }

private:
    friend class TransformHierarchy;

    core::WorldTransform m_world;
    bool m_isDirty = true;
};

} // namespace reality::engine
