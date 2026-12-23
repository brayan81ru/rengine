#include "Shadows/CascadeCache.h"
#include "Shadows/StaticCasterChanges.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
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

TEST_CASE("CascadeCache: only what an object that moves has covered is copied")
{
    CacheFixture f;
    const TexelRect whole{0, 0, f.settings.resolution, f.settings.resolution};
    // From above, X goes to the right of the map and Z down: see LightBasis. 1 m, with the camera in the middle.
    const auto getExpected = [&](std::size_t cascade, const glm::vec3& center) {
        const double texel = f.shapes[cascade].texelSize;
        const double half = 0.5 * f.settings.resolution;
        return std::array<double, 4>{(center.x - 0.5) / texel + half, (center.z - 0.5) / texel + half,
                                     (center.x + 0.5) / texel + half, (center.z + 0.5) / texel + half};
    };
    const auto check = [&](const TexelRect& rect, const std::array<double, 4>& expected) {
        // Everything, and no more than the margin.
        CHECK(rect.left <= expected[0]);
        CHECK(rect.top <= expected[1]);
        CHECK(rect.right >= expected[2]);
        CHECK(rect.bottom >= expected[3]);
        CHECK(rect.left > expected[0] - 3.0);
        CHECK(rect.top > expected[1] - 3.0);
        CHECK(rect.right < expected[2] + 3.0);
        CHECK(rect.bottom < expected[3] + 3.0);
    };
    const glm::vec3 first(2.0f, 1.0f, -3.0f);
    const glm::vec3 second(-4.0f, 1.0f, 0.5f);

    // The first time there is no copy at all.
    f.movable = {BoxAt(first)};
    for (const CascadeWork& cascade : f.Update())
    {
        CHECK(cascade.isDrawingMovable);
        CHECK(cascade.restored == whole);
    }
    // Then, where it was and not where it is.
    f.movable = {BoxAt(second)};
    for (std::size_t i = 0; i < 4; ++i)
    {
        CAPTURE(i);
        check(f.Update()[i].restored, getExpected(i, i == 0 ? first : second));
    }

    // While nothing moves the copy is not read, and it still has the last object.
    f.movable.clear();
    for (const CascadeWork& cascade : f.Update())
    {
        CHECK(!cascade.isDrawingMovable);
        CHECK(cascade.restored.IsEmpty());
    }
    f.movable = {BoxAt(first)};
    check(f.Update()[0].restored, getExpected(0, second));

    // Two of them: one rectangle around both.
    f.movable = {BoxAt(first), BoxAt(second)};
    f.Update();
    const TexelRect both = f.Update()[0].restored;
    const std::array<double, 4> a = getExpected(0, first);
    const std::array<double, 4> b = getExpected(0, second);
    check(both, {b[0], a[1], a[2], b[3]});

    // A static map that is drawn again leaves nothing of its copy.
    f.changes.spheres = {{{0.0, 0.0, 0.0}, 0.5}};
    for (const CascadeWork& cascade : f.Update())
    {
        CHECK(cascade.restored == whole);
    }
    f.changes.spheres.clear();
    CHECK(f.Update()[0].restored != whole);
    f.settings.isCaching = false;
    CHECK(f.Update()[0].restored == whole);

    // Partly out of the map.
    f.settings.isCaching = true;
    f.movable = {BoxAt({static_cast<float>(f.shapes[0].halfExtent), 0.0f, 0.0f})};
    f.Update();
    const TexelRect edge = f.Update()[0].restored;
    CHECK(edge.right == f.settings.resolution);
    CHECK(edge.left < edge.right);
}

TEST_CASE("CascadeCache: when the light turns the texels turn around the camera, however far it is")
{
    CacheFixture f;
    f.camera = {1.0e5, 20.0, -7.0e4};
    f.Update();
    const auto getTexel = [&](std::size_t cascade, const glm::dvec3& point) {
        const CascadePlacement placement = f.Update()[cascade].placement;
        const glm::dvec3 center = CascadeLayout::GetCenter(f.basis, f.shapes[cascade], placement);
        return glm::dvec2(f.basis.Transform(point) - center) / f.shapes[cascade].texelSize;
    };
    const glm::dvec3 point = f.camera + glm::dvec3(2.0, -1.0, 1.0);
    for (std::size_t cascade = 0; cascade < 4; ++cascade)
    {
        f.basis = LightBasis{};
        glm::dvec2 previous = getTexel(cascade, point);
        for (int frame = 1; frame < 200; ++frame)
        {
            const double angle = glm::radians(0.01 * frame);
            f.basis = LightBasis::FromDirection(glm::vec3(std::sin(angle), -std::cos(angle), 0.0));
            const glm::dvec2 texel = getTexel(cascade, point);
            // 0.01 degrees at 3 m of the camera and at the guard of the cascade, with some room for the whole texels.
            const glm::dvec2 change = texel - previous - glm::round(texel - previous);
            const double allowed = glm::radians(0.01) * (3.0 + 2.0 * f.shapes[cascade].guard) / f.shapes[cascade].texelSize;
            CHECK(glm::length(change) < allowed);
            previous = texel;
        }
    }
}
