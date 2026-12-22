#pragma once

#include <cstdint>

namespace reality::engine
{

// What a PrefabOverrideData changes. Stored in files: never reuse nor renumber a value, append. An unknown one is
// SceneResult::InvalidFile.
enum class PrefabOverrideKind : std::uint8_t
{
    SetProperty = 0, // Of a component that the prefab has, or of its transform.
    AddComponent = 1, // That the prefab does not have.
    RemoveComponent = 2, // Not the transform.
    RemoveEntity = 3, // With its descendants. Not the root.
};

} // namespace reality::engine
