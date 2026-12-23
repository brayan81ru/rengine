#include "Shadows/CascadeCache.h"
#include "Shadows/StaticCasterChanges.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

using namespace reality::renderer;
using reality::core::Aabb;

namespace
{

// The light comes from above: its x is that of the world, and its z the height.
struct CacheFixture
{
    std::span<const CascadeWork> Update()
    {
        shapes = CascadeLayout::MakeShapes(settings, 24.0f);
        return cache.Update(settings, basis, shapes, camera, changes, movable);
    }

    // The cascades that are drawn, one bit for each one.
    std::uint32_t UpdateStatic()
    {
        std::uint32_t bits = 0;
        const std::span<const CascadeWork> work = Update();
        for (std::size_t i = 0; i < work.size(); ++i)
        {
            bits |= work[i].isDrawingStatic ? 1u << i : 0u;
        }
        return bits;
    }

    std::uint32_t UpdateMovable()
    {
        std::uint32_t bits = 0;
        const std::span<const CascadeWork> work = Update();
        for (std::size_t i = 0; i < work.size(); ++i)
        {
            bits |= work[i].isDrawingMovable ? 1u << i : 0u;
        }
        return bits;
    }

    CascadeCache cache;
    CascadeSettings settings;
    LightBasis basis;
    CascadeLayout::Shapes shapes;
    glm::dvec3 camera{0.0};
    StaticCasterChanges changes;
    std::vector<Aabb> movable;
};

Aabb BoxAt(const glm::vec3& center)
{
    return {center - glm::vec3(0.5f), center + glm::vec3(0.5f)};
}

} // namespace

TEST_CASE("CascadeCache: what outdates every map")
{
    CacheFixture f;
    CHECK(f.Update().size() == 4);
    CHECK(f.UpdateStatic() == 0);
    f.cache.Invalidate();
    CHECK(f.UpdateStatic() == 15);
    CHECK(f.UpdateStatic() == 0);

    f.settings.casterDistance = 400.0f;
    CHECK(f.UpdateStatic() == 15);
    f.settings.maxErrorTexels = 1.0f;
    CHECK(f.UpdateStatic() == 15);
    f.settings.resolution = 1024;
    CHECK(f.UpdateStatic() == 15);
    f.settings.count = 2;
    CHECK(f.UpdateStatic() == 3);
    f.settings.count = 4;
    CHECK(f.UpdateStatic() == 15);
    f.basis = LightBasis::FromDirection({0.1f, -1.0f, 0.0f});
    CHECK(f.UpdateStatic() == 15);
    CHECK(f.UpdateStatic() == 0);
    f.changes.isEverything = true;
    CHECK(f.UpdateStatic() == 15);
    f.changes.isEverything = false;
    CHECK(f.UpdateStatic() == 0);
}

TEST_CASE("CascadeCache: the guard")
{
    CacheFixture f;
    f.Update();
    const double guard = f.shapes[0].guard;
    CHECK(guard == doctest::Approx(1.0));

    // Without updates in advance, until the guard is used.
    f.settings.updatesPerFrame = 0;
    f.Update();
    f.camera.x = guard * 0.99;
    CHECK(f.UpdateStatic() == 0);
    f.camera.x = guard * 1.01;
    CHECK(f.UpdateStatic() == 1);
    CHECK(f.UpdateStatic() == 0);
    CHECK(CascadeLayout::GetGuardUse(f.basis, f.shapes[0], f.Update()[0].placement, f.camera) < 0.2);

    // In advance, the one that has used the most, and one in each frame.
    f.camera = glm::dvec3(0.0);
    f.settings.updatesPerFrame = 1;
    f.Update();
    f.camera.x = guard * 0.45;
    CHECK(f.UpdateStatic() == 0);
    f.camera.x = guard * 0.6;
    CHECK(f.UpdateStatic() == 1);
    CHECK(f.UpdateStatic() == 0);
    f.camera.x = f.shapes[1].guard * 0.9;
    CHECK(f.UpdateStatic() == 1); // It could not wait: the other one does.
    CHECK(f.UpdateStatic() == 2);
    CHECK(f.UpdateStatic() == 0);
    f.camera.x = 1000.0;
    CHECK(f.UpdateStatic() == 15);
    CHECK(f.UpdateStatic() == 0);
}

TEST_CASE("CascadeCache: at walking speed, two cascades never coincide")
{
    CacheFixture f;
    f.Update();
    std::array<std::uint32_t, 4> updates{};
    for (int frame = 0; frame < 6000; ++frame)
    {
        f.camera += glm::dvec3(0.06, 0.0, 0.04);
        const std::uint32_t bits = f.UpdateStatic();
        CHECK((bits & (bits - 1)) == 0);
        for (std::size_t i = 0; i < updates.size(); ++i)
        {
            updates[i] += (bits >> i) & 1u;
        }
    }
    CHECK(updates[0] > updates[1]);
    CHECK(updates[1] > updates[2]);
    CHECK(updates[2] > updates[3]);
    CHECK(updates[3] > 5);
}

TEST_CASE("CascadeCache: something static that changes")
{
    CacheFixture f;
    f.Update();
    const auto change = [&](const glm::dvec3& center) {
        f.changes.spheres.assign(1, {center, 1.0});
        const std::uint32_t bits = f.UpdateStatic();
        f.changes.spheres.clear();
        CHECK(f.UpdateStatic() == 0);
        return bits;
    };
    CHECK(change({0.0, 0.0, 0.0}) == 15);
    CHECK(change({15.0, 0.0, 0.0}) == 14);
    CHECK(change({0.0, 0.0, 100.0}) == 8);
    CHECK(change({300.0, 0.0, 0.0}) == 0);
    CHECK(change({0.0, 400.0, 0.0}) == 15); // Towards the light it may cast a shadow.
    CHECK(change({0.0, 900.0, 0.0}) == 0);
    CHECK(change({0.0, -50.0, 0.0}) == 12); // Below what receives it.
}

TEST_CASE("CascadeCache: what moves, relative to the camera")
{
    CacheFixture f;
    f.camera = {1.0e5, 0.0, -1.0e5};
    CHECK(f.UpdateMovable() == 0);
    f.movable = {BoxAt({0.0f, 300.0f, 0.0f})};
    CHECK(f.UpdateMovable() == 15);
    CHECK(f.UpdateStatic() == 0);
    f.movable = {BoxAt({15.0f, 0.0f, 0.0f})};
    CHECK(f.UpdateMovable() == 14);
    f.movable = {BoxAt({500.0f, 0.0f, 0.0f}), BoxAt({0.0f, 0.0f, 100.0f})};
    CHECK(f.UpdateMovable() == 8);
    f.movable.clear();
    CHECK(f.UpdateMovable() == 0);
    CHECK(f.UpdateStatic() == 0);
}

TEST_CASE("CascadeCache: without it, the same places in every frame")
{
    CacheFixture cached;
    CacheFixture f;
    f.settings.isCaching = false;
    for (int frame = 0; frame < 300; ++frame)
    {
        cached.camera.x = f.camera.x = 0.13 * frame;
        const std::span<const CascadeWork> work = f.Update();
        CHECK(std::ranges::all_of(work, &CascadeWork::isDrawingStatic));
        CHECK(std::ranges::equal(work, cached.Update(), {}, &CascadeWork::placement, &CascadeWork::placement));
    }
}
