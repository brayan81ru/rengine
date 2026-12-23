#include "Shadows/LocalShadowCache.h"

#include "Shadows/StaticCasterChanges.h"

#include <RealityRenderer/Scene/PunctualLightProxy.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

using namespace reality::renderer;
using reality::core::Aabb;
using Kind = LocalShadowWork::Kind;

namespace
{

struct CacheFixture
{
    CacheFixture() { settings.atlasSize = 4096; }

    PunctualLightProxy& Add(const glm::dvec3& position, std::uint32_t side = 256, bool isVisible = true)
    {
        PunctualLightProxy& light = lights.emplace_back();
        light.position = position;
        light.intensity = 1.0f;
        light.isMovable = false;
        light.objectId = lights.size();
        requests.push_back({static_cast<std::uint32_t>(lights.size() - 1), side, side, 1.0f, isVisible});
        return light;
    }

    void Update()
    {
        cache.Update({lights, requests, settings, filter, changes, movers, glm::dvec3(0.0)});
        changes.isEverything = false;
        changes.spheres.clear();
        for (LocalShadowMover& mover : movers)
        {
            mover.hasMoved = false;
        }
    }

    std::uint32_t Count(Kind kind) const
    {
        return static_cast<std::uint32_t>(std::ranges::count(cache.GetWork(), kind, &LocalShadowWork::kind));
    }

    void AddMover(const glm::vec3& center, float half = 0.2f)
    {
        movers.push_back({Aabb(center - half, center + half), static_cast<std::uint32_t>(movers.size()), true});
    }

    LocalShadowCache cache;
    std::vector<PunctualLightProxy> lights;
    std::vector<LocalShadowRequest> requests;
    LocalShadowSettings settings;
    ShadowFilterSettings filter;
    StaticCasterChanges changes;
    std::vector<LocalShadowMover> movers;
};

} // namespace

TEST_CASE("LocalShadowCache: a light that stays still is drawn once")
{
    CacheFixture f;
    f.Add({0.0, 0.0, 0.0});
    f.Update();
    CHECK(f.Count(Kind::Static) == 6);
    CHECK(f.cache.GetWork().size() == 6);
    CHECK(f.cache.GetEntries()[0].map.side == 256);
    CHECK(f.cache.GetEntries()[0].readiness == 1.0f);
    for (int i = 0; i < 300; ++i)
    {
        f.lights[0].intensity = static_cast<float>(i % 3); // It flickers.
        f.lights[0].color.x = 0.01f * static_cast<float>(i);
        f.Update();
        CHECK(f.cache.GetWork().empty());
    }
}

TEST_CASE("LocalShadowCache: only the faces with something that moves are drawn, and only while it moves")
{
    CacheFixture f;
    f.Add({0.0, 0.0, 0.0});
    f.AddMover({3.0f, 0.0f, 0.0f}); // The face 1.
    f.Update();
    CHECK(f.Count(Kind::Static) == 6);
    REQUIRE(f.Count(Kind::Movable) == 1);
    CHECK(f.cache.GetWork().back().face == 1);
    CHECK(f.cache.GetEntries()[0].map.faces[1].isComposed);
    const TexelRect first = f.cache.GetWork().back().drawn;
    CHECK(f.cache.GetWork().back().restored == f.cache.GetEntries()[0].map.faces[1].tile.GetRect());

    f.Update(); // At rest.
    CHECK(f.cache.GetWork().empty());

    f.movers[0].bounds = Aabb(glm::vec3(2.8f, 0.3f, -0.2f), glm::vec3(3.2f, 0.7f, 0.2f));
    f.movers[0].hasMoved = true;
    f.Update();
    REQUIRE(f.cache.GetWork().size() == 1);
    CHECK(f.cache.GetWork()[0].kind == Kind::Movable);
    CHECK(f.cache.GetWork()[0].restored == first); // Where it was.
    CHECK_FALSE(f.cache.GetWork()[0].drawn == first);

    // To another face: the first one reads again what does not move.
    f.movers[0].bounds = Aabb(glm::vec3(-0.2f, 2.8f, -0.2f), glm::vec3(0.2f, 3.2f, 0.2f));
    f.movers[0].hasMoved = true;
    f.Update();
    REQUIRE(f.cache.GetWork().size() == 1);
    CHECK(f.cache.GetWork()[0].face == 3);
    CHECK_FALSE(f.cache.GetEntries()[0].map.faces[1].isComposed);
    CHECK(f.cache.GetEntries()[0].map.faces[3].isComposed);

    // Too far.
    f.movers[0].bounds = Aabb(glm::vec3(20.0f), glm::vec3(21.0f));
    f.movers[0].hasMoved = true;
    f.Update();
    CHECK(f.cache.GetWork().empty());
    CHECK_FALSE(f.cache.GetEntries()[0].map.faces[3].isComposed);
}

TEST_CASE("LocalShadowCache: a static change draws the faces that see it")
{
    CacheFixture f;
    f.Add({0.0, 0.0, 0.0});
    f.Add({100.0, 0.0, 0.0});
    f.AddMover({3.0f, 0.0f, 0.0f});
    f.Update();
    f.changes.spheres.push_back({{4.0, 0.0, 0.0}, 0.5});
    f.Update();
    CHECK(f.Count(Kind::Static) == 1);
    CHECK(f.Count(Kind::Movable) == 1); // What moves was over it.
    CHECK(f.cache.GetWork()[0].face == 1);
    CHECK(f.cache.GetWork()[1].restored == f.cache.GetEntries()[0].map.faces[1].tile.GetRect());
    f.changes.isEverything = true;
    f.Update();
    CHECK(f.Count(Kind::Static) == 12);
    f.Update();
    CHECK(f.cache.GetWork().empty());
    f.cache.Invalidate();
    f.Update();
    CHECK(f.Count(Kind::Static) == 12);
}

TEST_CASE("LocalShadowCache: a light that moves draws everything at once, and is static again when it stops")
{
    CacheFixture f;
    f.Add({0.0, 0.0, 0.0});
    f.AddMover({3.0f, 0.0f, 0.0f});
    f.Update();
    for (int i = 0; i < 5; ++i)
    {
        f.lights[0].position.y += 0.1;
        f.Update();
        CHECK(f.Count(Kind::Direct) == 6);
        CHECK(f.cache.GetWork().size() == 6);
        CHECK(f.cache.GetEntries()[0].map.shape.position == f.lights[0].position);
        CHECK(f.cache.GetEntries()[0].map.faces[0].isComposed);
    }
    std::uint32_t staticFaces = 0;
    std::uint32_t otherFaces = 0;
    for (int i = 0; i < 30; ++i)
    {
        f.Update();
        staticFaces += f.Count(Kind::Static);
        otherFaces += static_cast<std::uint32_t>(f.cache.GetWork().size()) - f.Count(Kind::Static);
    }
    CHECK(staticFaces == 6);
    CHECK(otherFaces == 1);
    CHECK_FALSE(f.cache.GetEntries()[0].map.faces[0].isComposed);
}

TEST_CASE("LocalShadowCache: another side is mixed with the old one, only in the view")
{
    CacheFixture f;
    f.Add({0.0, 0.0, 0.0});
    f.Add({5.0, 0.0, 0.0}, 256, false);
    f.Update();
    CHECK(f.cache.GetWork().size() == 12);
    const std::uint64_t used = f.cache.GetUsedTexels();
    f.requests[0].side = 128;
    f.requests[1].side = 128;
    f.Update();
    CHECK(f.cache.GetWork().size() == 12);
    CHECK(f.cache.GetEntries()[0].map.side == 128);
    CHECK(f.cache.GetEntries()[0].previous.side == 256);
    CHECK(f.cache.GetEntries()[1].map.side == 128);
    CHECK(f.cache.GetEntries()[1].previous.side == 0);
    float previous = 1.0f;
    int frames = 0;
    while (f.cache.GetEntries()[0].previousBlend > 0.0f)
    {
        const float blend = f.cache.GetEntries()[0].previousBlend;
        CHECK(previous - blend == doctest::Approx(1.0f / 17.0f));
        previous = blend;
        ++frames;
        f.Update();
        CHECK(f.cache.GetWork().empty());
    }
    CHECK(frames == 16);
    CHECK(previous == doctest::Approx(1.0f / 17.0f));
    CHECK(f.cache.GetUsedTexels() == used / 4);
}

TEST_CASE("LocalShadowCache: what does not fit in a frame waits, and gives no light until it is ready")
{
    CacheFixture f;
    f.settings.facesPerFrame = 12;
    for (int i = 0; i < 5; ++i)
    {
        f.Add({30.0 * i, 0.0, 0.0});
    }
    f.Update();
    CHECK(f.cache.GetWork().size() == 12);
    CHECK(f.cache.GetWaitingCount() == 3);
    CHECK(f.cache.GetEntries()[1].map.side == 256);
    CHECK(f.cache.GetEntries()[2].map.side == 0);
    CHECK(f.cache.GetEntries()[2].readiness == 0.0f);
    f.Update();
    CHECK(f.cache.GetEntries()[2].map.side == 256);
    CHECK(f.cache.GetEntries()[2].readiness == doctest::Approx(1.0f / 16.0f)); // It comes little by little.
    CHECK(f.cache.GetEntries()[0].readiness == 1.0f);
    f.Update();
    CHECK(f.cache.GetWork().size() == 6);
    CHECK(f.cache.GetWaitingCount() == 0);
    for (int i = 0; i < 16; ++i)
    {
        f.Update();
    }
    CHECK(f.cache.GetEntries()[4].readiness == 1.0f);

    // The lights that move take everything; the ones that wait get their turn.
    f.changes.spheres.push_back({{120.0, 3.0, 0.0}, 0.1});
    std::uint32_t waited = 0;
    for (int i = 0; i < 40; ++i)
    {
        for (int light = 0; light < 3; ++light)
        {
            f.lights[static_cast<std::size_t>(light)].position.y += 0.01;
        }
        f.Update();
        waited += f.Count(Kind::Static) == 0 && waited == static_cast<std::uint32_t>(i) ? 1u : 0u;
    }
    CHECK(waited < 20);
}

TEST_CASE("LocalShadowCache: the lights in the view take the room of the others")
{
    CacheFixture f;
    f.settings.atlasSize = 2048;
    f.settings.facesPerFrame = 64;
    f.settings.aheadFacesPerFrame = 64;
    f.filter.isUsingFarLayer = false; // Without wide tiles.
    f.Add({0.0, 0.0, 0.0}, 512); // 6 of the 16 tiles.
    f.Add({30.0, 0.0, 0.0}, 512, false);
    f.Add({60.0, 0.0, 0.0}, 512, false);
    f.Update();
    CHECK(f.cache.GetEntries()[1].map.side == 512);
    CHECK(f.cache.GetEntries()[2].map.side == 0); // There is no room, and it does not take that of another one.
    CHECK(f.cache.GetWaitingCount() == 0);

    // The camera turns, and the last one enters. Nothing is seen of it before it has its map.
    std::ranges::swap(f.requests[1], f.requests[2]);
    f.requests[1].isVisible = true;
    f.Update();
    CHECK(f.cache.GetEntries()[1].map.side == 512);
    CHECK(f.cache.GetEntries()[1].readiness == 1.0f);
    CHECK(f.cache.GetEntries()[2].map.side == 0);
    CHECK(f.cache.GetEntries()[0].map.side == 512);

    // All of them in the view: a smaller side is better than nothing.
    f.requests[2].isVisible = true;
    f.Update();
    CHECK(f.cache.GetEntries()[2].map.side == 256);
    CHECK(f.cache.GetEntries()[1].map.side == 512);
}

TEST_CASE("LocalShadowCache: what moves around a light out of the view waits until it enters")
{
    CacheFixture f;
    f.Add({0.0, 0.0, 0.0}, 256, false);
    f.AddMover({3.0f, 0.0f, 0.0f});
    f.Update();
    CHECK(f.Count(Kind::Static) == 6);
    CHECK(f.Count(Kind::Movable) == 0);
    for (int i = 0; i < 10; ++i)
    {
        f.movers[0].hasMoved = true;
        f.Update();
        CHECK(f.cache.GetWork().empty());
    }
    f.requests[0].isVisible = true;
    f.Update();
    CHECK(f.Count(Kind::Movable) == 1);
    CHECK(f.cache.GetWork().size() == 1);
    CHECK(f.cache.GetEntries()[0].readiness == 1.0f);
}

TEST_CASE("LocalShadowCache: without the cache, every face in every frame")
{
    CacheFixture f;
    f.settings.isCaching = false;
    f.Add({0.0, 0.0, 0.0});
    f.AddMover({3.0f, 0.0f, 0.0f});
    for (int i = 0; i < 5; ++i)
    {
        f.Update();
        CHECK(f.Count(Kind::Static) == 6);
        CHECK(f.Count(Kind::Movable) == 1);
    }
}
