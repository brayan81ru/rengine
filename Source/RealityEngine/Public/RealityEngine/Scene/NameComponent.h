#pragma once

#include <string>

namespace reality::engine
{

// The name of an entity, for people: neither unique nor an identity, which is SceneEntityId. An entity without it, as those
// of the scenes saved before it existed, is shown by its type.
//
// Saved as "NameComponent", with the property "Name"; in an instance of a prefab, as any other override. Not for the logic
// of the game: use Tag. Threads: see World.
struct NameComponent
{
    std::string m_name; // UTF-8 (otherwise the scene cannot be saved).
};

} // namespace reality::engine
