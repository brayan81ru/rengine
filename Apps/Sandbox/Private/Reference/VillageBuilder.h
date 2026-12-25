#pragma once

#include "../SceneEntities.h"

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// Generates Assets/Scenes/Village.rscene of the sample project (see VillageExport), the reference scene of docs/architecture/performance.md: what a level of a game has, in the amounts of one. A village of
// two streets with a forest around, of the assets of Assets/Village:
// - houses, streets of cobbles, rocks, barrels and fences: meshes with clusters, and many small ones;
// - trees, bushes and grass, of masked cards. The grass casts no shadow, as is usual;
// - a street lamp or a lantern every few meters, all with shadows, more than r.Shadows.Local.MaxLights;
// - people who walk, some with a lantern, and a windmill;
// - the glass of the windows and of a market, which blends.
//
// The numbers at random have a fixed seed: the scene is always the same one. Only what moves is Movable, and it has the
// tag that VillageCrowd gives it.
class VillageBuilder
{
public:
    VillageBuilder() = delete;

    // Returns only the camera, the Sun and the sky.
    static SceneEntities Build(engine::World& world);
};

} // namespace reality::sandbox
