#include "ForwardPlus/LightGridLayout.h"
#include "ForwardPlus/LightGridSettings.h"

#include "../RealityRHI/Gpu/ScopedCVar.h"

#include <RealityRenderer/Scene/RelativeCamera.h>

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>

using namespace reality::renderer;

namespace
{

constexpr float kNear = 0.1f;

RelativeCamera MakeCamera()
{
    RelativeCamera camera;
    camera.projection = glm::mat4(0.0f);
    camera.projection[0][0] = 1.25f;
    camera.projection[1][1] = 2.0f;
    camera.projection[2][0] = 0.1f; // Off center, as with a jitter.
    camera.projection[2][1] = -0.05f;
    camera.projection[2][3] = -1.0f;
    camera.projection[3][2] = kNear;
    return camera;
}

} // namespace

TEST_CASE("LightGridSettings: the defaults of the CVars are those of the struct, and the limits are kept")
{
    const LightGridSettings defaults;
    LightGridSettings settings = LightGridSettings::FromCVars();
    CHECK(settings.isEnabled == defaults.isEnabled);
    CHECK(settings.tileSize == defaults.tileSize);
    CHECK(settings.sliceCount == defaults.sliceCount);
    CHECK(settings.maxDistance == defaults.maxDistance);
    for (const std::int32_t value : {std::numeric_limits<std::int32_t>::min(), 0, std::numeric_limits<std::int32_t>::max()})
    {
        const ScopedCVar tile("r.ForwardPlus.TileSize", value);
        const ScopedCVar slices("r.ForwardPlus.Slices", value);
        settings = LightGridSettings::FromCVars();
        CHECK(settings.tileSize == (value > 0 ? 256 : 16));
        CHECK(settings.sliceCount == (value > 0 ? 64 : 1));
    }
    const ScopedCVar distance("r.ForwardPlus.MaxDistance", -5.0f);
    CHECK(LightGridSettings::FromCVars().maxDistance == 1.0f);
}

TEST_CASE("LightGridLayout: cells enough for the image and for the lights")
{
    const LightGridSettings settings;
    const auto make = [&](std::uint32_t width, std::uint32_t height, std::uint32_t lights) {
        return LightGridLayout::MakeConstants(MakeCamera(), kNear, {width, height}, settings, lights);
    };
    CHECK(make(1920, 1080, 256).gridSize == glm::uvec3(30, 17, 24));
    CHECK(make(1, 1, 1).gridSize == glm::uvec3(1, 1, 24));
    CHECK(make(64, 65, 1).gridSize == glm::uvec3(1, 2, 24));
    CHECK(make(64, 64, 0).wordsPerCell == 0);
    CHECK(make(64, 64, 1).wordsPerCell == 1);
    CHECK(make(64, 64, 32).wordsPerCell == 1);
    CHECK(make(64, 64, 33).wordsPerCell == 2);
    CHECK(LightGridLayout::GetWordCount(make(1920, 1080, 256)) == 30 * 17 * 24 * 8);
    CHECK(LightGridLayout::GetWordCount(make(1920, 1080, 0)) == 1);
}

TEST_CASE("LightGridLayout: exponential slices, the first one from the camera and the last one to infinity")
{
    const LightGridSettings settings;
    const LightGridConstants grid = LightGridLayout::MakeConstants(MakeCamera(), kNear, {640, 360}, settings, 1);
    const auto getSlice = [&](double distance) {
        return LightGridLayout::GetCell(grid, {0, 0}, static_cast<float>(distance)).z;
    };
    CHECK(getSlice(0.0) == 0);
    CHECK(getSlice(kNear * 1.001) == 0);
    const double ratio = std::pow(500.0 / kNear, 1.0 / 23.0);
    for (std::uint32_t slice = 1; slice < 24; ++slice)
    {
        const double start = kNear * std::pow(ratio, slice);
        CHECK(getSlice(start * 0.9999) == slice - 1);
        CHECK(getSlice(start * 1.0001) == slice);
    }
    CHECK(getSlice(1.0e30) == 23);
    CHECK(getSlice(std::numeric_limits<double>::infinity()) == 23);
    CHECK(LightGridLayout::GetCell(grid, {639, 359}, 1.0f).x == 9);
    CHECK(LightGridLayout::GetCell(grid, {639, 359}, 1.0f).y == 5);

    LightGridSettings single;
    single.sliceCount = 1;
    const LightGridConstants one = LightGridLayout::MakeConstants(MakeCamera(), kNear, {640, 360}, single, 1);
    CHECK(LightGridLayout::GetCell(one, {0, 0}, 1.0e-3f).z == 0);
    CHECK(LightGridLayout::GetCell(one, {0, 0}, 1.0e9f).z == 0);
}

TEST_CASE("LightGridLayout: a point of the screen at a distance is where the projection says")
{
    const RelativeCamera camera = MakeCamera();
    const LightGridConstants grid = LightGridLayout::MakeConstants(camera, kNear, {640, 360}, {}, 1);
    for (const glm::vec3& point : {glm::vec3(1.0f, 2.0f, -3.0f), glm::vec3(-40.0f, 5.0f, -100.0f)})
    {
        const glm::vec4 clip = camera.projection * glm::vec4(point, 1.0f);
        const glm::vec2 view =
            (glm::vec2(clip) / clip.w + glm::vec2(grid.clipToView.z, grid.clipToView.w)) * glm::vec2(grid.clipToView)
            * -point.z;
        CHECK(view.x == doctest::Approx(point.x).epsilon(1e-5));
        CHECK(view.y == doctest::Approx(point.y).epsilon(1e-5));
    }
}
