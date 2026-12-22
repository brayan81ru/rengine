#pragma once

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/PrefabLibrary.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>

#include <filesystem>

namespace reality::core
{
class AssetLoader;
}

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// The scene of the demo as a .rscene: saves it, loads it in place of the current one, and puts in it two instances of
// a prefab that is made in memory, a crate with a ball on top: one as it is and the other with overrides (another
// mesh and rotation for the ball, and a ball added above it). Everything that fails is logged.
//
// Lifetime: the World and the AssetLoader must outlive it.
// Threads: the Game Thread, outside of the systems.
class SandboxSceneFile
{
public:
    SandboxSceneFile(engine::World& world, core::AssetLoader& loader);

    void CreatePrefabInstances();

    // Once per frame: finishes the loads of prefabs.
    void Update() { m_prefabs.Update(); }

    engine::SceneEntityIds& GetIds() noexcept { return m_ids; }

    bool Save(const std::filesystem::path& file);

    // false, and the World stays as it was, if the file cannot be loaded or lacks the camera, the Sun or the sky.
    bool Load(const std::filesystem::path& file);

private:
    engine::SceneContext GetContext() noexcept;

    engine::World& m_world;
    core::TypeRegistry m_types;
    engine::ComponentRegistry m_components;
    engine::SceneEntityIds m_ids;
    engine::PrefabLibrary m_prefabs; // It uses the types.
};

} // namespace reality::sandbox
