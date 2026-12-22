#pragma once

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{

class ComponentRegistry;
class PrefabLibrary;
class SceneEntityIds;
class World;

// What SceneLoader and SceneSaver work with. All of it outlives them.
struct SceneContext
{
    World& world;
    SceneEntityIds& ids; // Of that world.
    const ComponentRegistry& components;
    const core::TypeRegistry& types; // Frozen.
    const PrefabLibrary& prefabs;
};

} // namespace reality::engine
