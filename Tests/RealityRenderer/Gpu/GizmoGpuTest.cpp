// The debug draw over the image of a SceneRenderer. The scenes are black and the format is not sRGB, so a white
// primitive leaves in each pixel its opacity.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include <RealityCore/DebugDraw/DebugDrawQueue.h>
#include <RealityCore/DebugDraw/DebugShapes.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <string_view>

using namespace reality;
using core::AssetId;
using core::DebugDepthMode;
using core::DebugStyle;
using renderer::SceneDebugView;

namespace
{

constexpr std::uint32_t kSize = 256;
constexpr glm::vec4 kWhite(1.0f);

struct GizmoFixture : RendererFixture
{
    explicit GizmoFixture(rhi::Device& usedDevice, std::uint32_t outputSize = kSize, std::uint32_t imageSize = kSize)
        : RendererFixture(usedDevice, nvrhi::Format::RGBA8_UNORM, outputSize, imageSize)
    {
    }

    void Line(const glm::dvec3& start, const glm::dvec3& end, const DebugStyle& style)
    {
        scene.debugDraw.m_lines.push_back({start, end, style});
    }

    Image Draw() { return Render(SceneDebugView::None); }

    bool HasPass(std::string_view name) const
    {
        const auto passes = graph.GetPasses();
        return std::any_of(passes.begin(), passes.end(), [&](const auto& pass) { return pass.name == name; });
    }
};

// Pixels that are covered in a row or in a column, counting the partial ones: the thickness of what crosses it.
double SumRow(const Image& image, std::uint32_t y)
{
    double sum = 0.0;
    for (std::uint32_t x = 0; x < image.width; ++x)
    {
        sum += image.At(x, y)[0] / 255.0;
    }
    return sum;
}

double SumColumn(const Image& image, std::uint32_t x)
{
    double sum = 0.0;
    for (std::uint32_t y = 0; y < image.height; ++y)
    {
        sum += image.At(x, y)[0] / 255.0;
    }
    return sum;
}

void CheckNear(double value, double expected, double error)
{
    INFO(value, " instead of ", expected);
    CHECK(std::abs(value - expected) <= error);
}

} // namespace

TEST_CASE("Gizmos: lines have the same thickness near and far")
{
    RunValidated([](rhi::Device& device) {
        GizmoFixture f(device);
        for (const float thickness : {0.5f, 1.0f, 2.0f, 3.5f, 9.0f})
        {
            for (const double distance : {0.6, 1.0, 13.0, 1.0e3, 1.0e6})
            {
                CAPTURE(thickness);
                CAPTURE(distance);
                f.scene.debugDraw.Clear();
                // Vertical, not in the center of a pixel, and longer than the screen.
                f.Line({0.123 * distance, -2.0 * distance, -distance}, {0.123 * distance, 2.0 * distance, -distance},
                       {kWhite, thickness});
                const Image image = f.Draw();
                for (const std::uint32_t row : {0u, 17u, 128u, 255u})
                {
                    CheckNear(SumRow(image, row), thickness, 0.03);
                }
            }
        }

        // One line that goes from near to very far.
        f.scene.debugDraw.Clear();
        const glm::dvec3 direction(0.25, -0.5, -1.0);
        f.Line(glm::dvec3(-0.3, 0.42, 0.0) + direction * 0.6, glm::dvec3(-0.3, 0.42, 0.0) + direction * 1.0e5,
               {kWhite, 3.0f});
        const Image image = f.Draw();
        // On the screen it goes from (-0.25, 0.2) to (0.25, -0.5): 5 pixels across every 7 rows, which are a period.
        const double expected = 3.0 * std::sqrt(1.0 + 25.0 / 49.0);
        for (std::uint32_t first = 108; first < 180; first += 7)
        {
            CAPTURE(first);
            double sum = 0.0;
            for (std::uint32_t row = first; row < first + 7; ++row)
            {
                sum += SumRow(image, row);
            }
            CheckNear(sum / 7.0, expected, 0.03);
        }
    });
}

TEST_CASE("Gizmos: lines that cross the plane of the camera, or whose ends are out of any screen")
{
    RunValidated([](rhi::Device& device) {
        GizmoFixture f(device);
        // From behind of the camera, below it.
        for (const double behind : {0.0, 1.0, 1.0e5})
        {
            CAPTURE(behind);
            f.scene.debugDraw.Clear();
            f.Line({0.001, -0.7, behind}, {0.001, -0.7, -1.0e4}, {kWhite, 4.0f});
            const Image image = f.Draw();
            for (std::uint32_t row = 131; row < kSize; ++row)
            {
                CAPTURE(row);
                CheckNear(SumRow(image, row), 4.0, 0.05);
            }
            CHECK(SumRow(image, 120) == 0.0);
        }

        // Next to the near plane, with its ends at millions of pixels, and almost horizontal.
        f.scene.debugDraw.Clear();
        f.Line({-1.0e5, -100.0, -0.51}, {1.0e5, 100.0, -0.51}, {kWhite, 3.0f});
        Image image = f.Draw();
        for (std::uint32_t column = 0; column < kSize; column += 5)
        {
            CAPTURE(column);
            CheckNear(SumColumn(image, column), 3.0, 0.05);
        }

        // Nothing: behind, out of each side, and a triangle behind.
        f.scene.debugDraw.Clear();
        f.Line({-1.0, 0.0, 1.0}, {1.0, 0.0, 3.0}, {kWhite, 5.0f});
        f.Line({-3.0, 9.0, -1.0}, {3.0, 1.5, -1.0}, {kWhite, 5.0f});
        f.Line({-1.5, -9.0, -1.0}, {-1.5, 9.0, -1.0}, {kWhite, 5.0f});
        f.scene.debugDraw.m_triangles.push_back({{-1.0, -1.0, 1.0}, {1.0, -1.0, 1.0}, {0.0, 1.0, 1.0}, {kWhite}});
        CHECK(f.Draw().CountDifferent({0, 0, 0, 255}) == 0);

        // Without length: a dot.
        f.scene.debugDraw.Clear();
        f.Line({0.0, 0.0, -2.0}, {0.0, 0.0, -2.0}, {kWhite, 10.0f});
        image = f.Draw();
        double area = 0.0;
        for (std::uint32_t row = 0; row < kSize; ++row)
        {
            area += SumRow(image, row);
        }
        CheckNear(area, 3.14159265 * 25.0, 0.8);
    });
}

TEST_CASE("Gizmos: what is behind the scene is hidden, dimmed or drawn, and what is on a surface is seen")
{
    RunValidated([](rhi::Device& device) {
        for (const std::uint32_t imageSize : {kSize, kSize / 2}) // While the window changes, the image has another size.
        {
            CAPTURE(imageSize);
            GizmoFixture f(device, kSize, imageSize);
            // A black wall in the right half of the image.
            const AssetId black = f.AddMaterial(
                "Black", MaterialBuilder().Parameter("BaseColorFactor", {0.0f, 0.0f, 0.0f, 1.0f}));
            f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), black, {2.0, 0.0, -2.0}).world.m_scale =
                glm::dvec3(2.0);

            struct Case
            {
                double distance;
                DebugDepthMode mode;
                double opacity; // In front of the wall.
            };
            constexpr std::array kCases{
                Case{3.0, DebugDepthMode::Tested, 0.0},  Case{3.0, DebugDepthMode::Dimmed, 0.25},
                Case{3.0, DebugDepthMode::Always, 1.0},  Case{2.0, DebugDepthMode::Tested, 1.0},
                Case{1.5, DebugDepthMode::Tested, 1.0},  Case{1.5, DebugDepthMode::Dimmed, 1.0},
                Case{2.02, DebugDepthMode::Tested, 0.0},
            };
            for (const Case& test : kCases)
            {
                CAPTURE(test.distance);
                CAPTURE(static_cast<int>(test.mode));
                const DebugStyle style{kWhite, 4.0f, test.mode};
                f.scene.debugDraw.Clear();
                f.Line({-test.distance, 0.25 * test.distance, -test.distance},
                       {test.distance, 0.25 * test.distance, -test.distance}, style);
                // The lower half.
                const double d = test.distance;
                f.scene.debugDraw.m_triangles.push_back(
                    {{-d, 0.0, -d}, {-d, -2.0 * d, -d}, {3.0 * d, 0.0, -d}, style});
                const Image image = f.Draw();
                for (const std::uint32_t column : {20u, 100u})
                {
                    CheckNear(image.At(column, 96)[0] / 255.0, 1.0, 0.005);
                    CheckNear(image.At(column, 140)[0] / 255.0, 1.0, 0.005);
                }
                for (const std::uint32_t column : {135u, 200u})
                {
                    CheckNear(image.At(column, 96)[0] / 255.0, test.opacity, 0.005);
                    CheckNear(image.At(column, 135)[0] / 255.0, test.opacity, 0.005);
                }
            }

            const ScopedCVar opacity("r.DebugDraw.OccludedOpacity", 0.75f);
            f.scene.debugDraw.Clear();
            f.Line({-3.0, 0.0, -3.0}, {3.0, 0.0, -3.0}, {kWhite, 4.0f, DebugDepthMode::Dimmed});
            CheckNear(f.Draw().At(200, 128)[0] / 255.0, 0.75, 0.005);
        }
    });
}

TEST_CASE("Gizmos: colors, opacity and order")
{
    RunValidated([](rhi::Device& device) {
        for (const nvrhi::Format format : {nvrhi::Format::SRGBA8_UNORM, nvrhi::Format::RGBA8_UNORM})
        {
            CAPTURE(nvrhi::getFormatInfo(format).name);
            RendererFixture f(device, format);
            const auto addTriangle = [&](const glm::vec4& color, double distance) {
                f.scene.debugDraw.m_triangles.push_back({{-9.0, -9.0, -distance},
                                                         {9.0, -9.0, -distance},
                                                         {0.0, 18.0, -distance},
                                                         {color, 0.0f, DebugDepthMode::Tested}});
            };
            // 0.5 linear is the code 188. The order is the one of drawing and not the one of depth.
            addTriangle({1.0f, 0.0f, 0.0f, 1.0f}, 1.0);
            addTriangle({0.0f, 0.5f, 1.0f, 1.0f}, 3.0);
            CHECK(f.Render(SceneDebugView::None).CountDifferent({0, 188, 255, 255}) == 0);
            // Lines go over the triangles, and over the debug views.
            f.scene.debugDraw.m_lines.push_back({{-9.0, 0.0, -4.0}, {9.0, 0.0, -4.0}, {{1.0f, 1.0f, 0.0f, 1.0f}, 8.0f}});
            const Image image = f.Render(SceneDebugView::Normal);
            CHECK(Image::IsClose(image.At(32, 32), {255, 255, 0, 255}));
            CHECK(Image::IsClose(image.At(32, 10), {0, 188, 255, 255}));
        }
    });
}

TEST_CASE("Gizmos: at 1000 km the image is the one at the origin, also while the camera moves")
{
    RunValidated([](rhi::Device& device) {
        GizmoFixture f(device);
        const auto draw = [&](const glm::dvec3& origin, int step) {
            core::DebugDrawQueue queue;
            const glm::dvec3 center = origin + glm::dvec3(0.25, -0.125, -3.0);
            core::DebugShapes::Sphere(queue, center, 1.0, {kWhite, 2.0f});
            core::DebugShapes::Box(queue, core::WorldAabb(center - glm::dvec3(0.5), center + glm::dvec3(0.5)));
            core::DebugShapes::Arrow(queue, center, center + glm::dvec3(1.0, 1.0, 0.5), 0.25);
            core::DebugShapes::Arc(queue, center, {0.0, 1.0, 0.0}, {1.0, 0.0, 0.0}, 2.0, 1.5);
            f.scene.debugDraw.Clear();
            queue.CopyTo(f.scene.debugDraw);
            f.scene.camera->position =
                origin + glm::dvec3(1.0 / 1024.0, 3.0 / 1024.0, 0.0) * static_cast<double>(step);
            return f.Draw();
        };
        for (int step = 0; step < 4; ++step)
        {
            CAPTURE(step);
            const Image atOrigin = draw(glm::dvec3(0.0), step);
            const Image atDistance = draw({1.0e6, 1.0e6, -1.0e6}, step);
            CHECK(atOrigin.CountDifferent({0, 0, 0, 255}) > 1000);
            // The points of the circles are rounded in another way, to 1e-10 m.
            std::uint32_t different = 0;
            int largest = 0;
            for (std::uint32_t y = 0; y < kSize; ++y)
            {
                for (std::uint32_t x = 0; x < kSize; ++x)
                {
                    const int difference = std::abs(atOrigin.At(x, y)[0] - atDistance.At(x, y)[0]);
                    different += difference != 0 ? 1u : 0u;
                    largest = std::max(largest, difference);
                }
            }
            CAPTURE(different);
            CHECK(largest <= 1);
        }
    });
}

TEST_CASE("Gizmos: nothing is declared without primitives or disabled, and there is room for many")
{
    RunValidated([](rhi::Device& device) {
        GizmoFixture f(device);
        f.Draw();
        CHECK_FALSE(f.HasPass("DebugDraw"));
        CHECK_FALSE(f.HasPass("UploadDynamicBuffer"));

        f.Line({-9.0, 0.0, -1.0}, {9.0, 0.0, -1.0}, {kWhite, 4.0f});
        CHECK(f.Draw().At(128, 128)[0] == 255);
        CHECK(f.HasPass("DebugDraw"));
        {
            const ScopedCVar enabled("r.DebugDraw.Enabled", false);
            CHECK(f.Draw().CountDifferent({0, 0, 0, 255}) == 0);
            CHECK_FALSE(f.HasPass("DebugDraw"));
            CHECK_FALSE(f.HasPass("UploadDynamicBuffer"));
        }

        // More than the initial capacity several times, while it is being used. Only the last ones are seen.
        for (const int count : {1500, 9000, 70000})
        {
            CAPTURE(count);
            f.scene.debugDraw.Clear();
            for (int i = 0; i < count; ++i)
            {
                f.Line({0.0, 0.0, 1.0}, {1.0, 0.0, 1.0}, {kWhite, 1.0f});
                f.scene.debugDraw.m_triangles.push_back({});
            }
            f.Line({-9.0, 0.5, -1.0}, {9.0, 0.5, -1.0}, {kWhite, 4.0f});
            f.scene.debugDraw.m_triangles.push_back(
                {{-1.0, -1.0, -1.0}, {1.0, -1.0, -1.0}, {0.0, 0.0, -1.0}, {kWhite}});
            const Image image = f.Draw();
            CHECK(image.At(128, 64)[0] == 255);
            CHECK(image.At(128, 200)[0] == 255);
            CHECK(image.At(128, 100)[0] == 0);
        }
    });
}
