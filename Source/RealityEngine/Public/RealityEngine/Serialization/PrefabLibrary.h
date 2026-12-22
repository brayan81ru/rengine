#pragma once

#include <RealityCore/Assets/AssetLoadStatus.h>
#include <RealityCore/Formats/AssetId.h>

#include <memory>

namespace reality::core
{
class AssetLoader;
class TypeRegistry;
}

namespace reality::engine
{

struct SceneData;

// The prefabs in memory, to make instances and to know how each one differs from its prefab when it is saved.
//
//   library.Request(prefab);                     // Or RequestAll with a scene.
//   ... each frame: library.Update(); ...
//   if (library.GetStatus(prefab) == AssetLoadStatus::Ready) { loader.Instantiate(prefab, ...); }
//
// Ownership: the application. It keeps every prefab until it is destroyed.
// Lifetime: the AssetLoader and the TypeRegistry must outlive it.
// Threads: the Game Thread. It never waits for a load.
class PrefabLibrary
{
public:
    PrefabLibrary(core::AssetLoader& loader, const core::TypeRegistry& types);
    ~PrefabLibrary();

    PrefabLibrary(const PrefabLibrary&) = delete;
    PrefabLibrary& operator=(const PrefabLibrary&) = delete;

    // Starts the load of a prefab and, as they are known, of those inside of it. Nothing if it is already there.
    // prefab: not zero (asserted).
    void Request(core::AssetId prefab);

    // The ones of all the instances of a scene.
    void RequestAll(const SceneData& data);

    // Once per frame: reads what has finished loading.
    void Update();

    // For prefabs that were made in memory: by an editor that has just saved one, or by tests. Replaces the one that
    // was there: the instances of the World do not change until they are loaded again.
    void Set(core::AssetId prefab, SceneData data);

    // Ready: it and all those inside of it. Failed: any of them did, or it contains itself, which is logged once.
    // Pending also if nobody has requested it.
    core::AssetLoadStatus GetStatus(core::AssetId prefab) const;

    // nullptr unless it is Ready. Valid until Set with the same prefab.
    const SceneData* Find(core::AssetId prefab) const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::engine
