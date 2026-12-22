#pragma once

#include <RealityEngine/Serialization/SceneEntityId.h>

namespace reality::engine
{

// The identity of an entity in files. Only those that were loaded, saved or referred to have it.
//
// Read only: SceneEntityIds is who adds it. Not reflected: SceneEntityData has it. Threads: see World.
class SceneIdComponent
{
public:
    SceneEntityId Get() const noexcept { return m_id; }

private:
    friend class SceneEntityIds;

    explicit SceneIdComponent(SceneEntityId id) noexcept
        : m_id(id)
    {
    }

    SceneEntityId m_id;
};

} // namespace reality::engine
